#include "../include/planificador_largo_plazo.h"

// Flag global que avisa al resto de los hilos (corto plazo, server escucha, etc.)
// que hubo un BSOD y hay que cortar la ejecucion de manera ordenada.
// volatile: para que el compilador no la cachee y la relea siempre desde memoria.
volatile bool shutdown_por_bsod = false;


void *planificador_largo_plazo(void *args){

    args_planificador_largo_plazo *contexto = (args_planificador_largo_plazo*) args;

    // Le pasamos `args` (el puntero que ya nos llego), NO `&args`.
    // Antes pasaba `&args`, lo que era la direccion de la variable LOCAL `args`
    // dentro de esta funcion (un void**). El hilo de atencion_blue_screen
    // lo casteaba a args_planificador_largo_plazo* y leia basura -> data
    // corrupta / segfault al tocar contexto->logger.
    pthread_t tid_atencion_blue_screen;
    pthread_create(&tid_atencion_blue_screen, NULL, atencion_blue_screen, args);
    pthread_detach(tid_atencion_blue_screen);


    while(!shutdown_por_bsod){

        log_info(contexto->logger, "Proceso esperando a entrar en la cola de new en largo plazo");

        /* El semaforo empieza en cero, cuando el sv escucha recibe un nuevo proceso,
           crea el pcb y hace un post */
        sem_wait(&sem_procesos_new);

        // Despues del wait revisamos otra vez: puede haber posteado el shutdown
        // para destrabar al planificador y que salga del loop.
        if (shutdown_por_bsod) break;

        pthread_mutex_lock(&mutex_colas);
        t_pcb* pcb = list_remove(cola_new, 0);
        pthread_mutex_unlock(&mutex_colas);

        if (pcb == NULL) continue;

        cambiar_estado(pcb, READY);

        log_info(contexto->logger, "(%d) Proceso entrando a la cola de ready desde largo plazo a corto plazo", pcb->pid);

        sem_post(&sem_procesos_ready);
    }

    log_info(contexto->logger, "Planificador de largo plazo finalizado");
    return NULL;
}

void *atencion_blue_screen(void *args){
    args_planificador_largo_plazo *contexto = (args_planificador_largo_plazo*) args;

    int valor_fin;

    // Si recv_blue_screen falla (porque kernel memory se desconecto, por ejemplo),
    // simplemente salimos sin disparar BSOD para no terminar el sistema por error.
    if (!recv_blue_screen(socket_kernel_memory, &valor_fin)) {
        log_warning(contexto->logger, "Hilo de Blue Screen termino sin recibir BSOD (KM desconectado?)");
        return NULL;
    }

    log_info(contexto->logger, "## BSOD recibido desde Kernel Memory - finalizando todos los procesos");

    // Marcamos shutdown ANTES de finalizar procesos para que los otros hilos
    // empiecen a salir de sus loops mientras nosotros limpiamos.
    shutdown_por_bsod = true;

    finalizar_procesos();

    // Posteamos los semaforos para destrabar a cualquier hilo que este en
    // sem_wait. Como ya marcamos shutdown_por_bsod, al despertarse van a
    // chequear la flag y salir del while.
    sem_post(&sem_procesos_new);
    sem_post(&sem_procesos_ready);
    sem_post(&sem_cpus_libres);

    return NULL;
}


void finalizar_procesos(){

    pthread_mutex_lock(&mutex_cpus);
    while(!list_is_empty(cpus_usadas)){
        t_cpu_usadas* info = list_remove(cpus_usadas, 0);
        //send_desalojo_cpu(info->socket, DESALOJO_FINALIZAR);
        send_liberar_estructuras(socket_kernel_memory, info->pid);
        free(info);
    }
    pthread_mutex_unlock(&mutex_cpus);

    // La consigna dice "se deberan finalizar TODOS los Procesos", asi que
    // recorremos las 6 colas que pueden tener PCBs activos (cola_exit ya esta
    // finalizada por definicion).
    vaciar_y_finalizar_cola(cola_new);
    vaciar_y_finalizar_cola(cola_ready);
    vaciar_y_finalizar_cola(cola_exec);
    vaciar_y_finalizar_cola(cola_block);
    vaciar_y_finalizar_cola(cola_susp_ready);
    vaciar_y_finalizar_cola(cola_susp_block);
}

void vaciar_y_finalizar_cola(t_list* cola){
    pthread_mutex_lock(&mutex_colas);
    while(!list_is_empty(cola)) {
        t_pcb* pcb = list_remove(cola, 0);

        if(pcb->ya_esta_inicializado) {
            send_liberar_estructuras(socket_kernel_memory, pcb->pid);
        }

        sin_mutex_cambiar_estado(pcb, EXIT);

        log_info(logger, "## (%d) finalizó su ejecución con motivo de BSOD", pcb->pid);
    }
    pthread_mutex_unlock(&mutex_colas);
}
