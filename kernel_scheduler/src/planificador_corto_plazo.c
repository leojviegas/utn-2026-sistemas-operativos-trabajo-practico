#include "../include/planificador_corto_plazo.h"

pthread_mutex_t mutex_compactacion;
volatile bool compactacion_en_curso = false;

void inicializar_compactacion(){
    pthread_mutex_init(&mutex_compactacion, NULL);
}


void *planificador_corto_plazo(void *args){

    args_planificador_corto_plazo *contexto = (args_planificador_corto_plazo*) args;

    switch (obtener_algoritmo_planificacion()) {

    case ALGORITMO_FIFO:
        while (!shutdown_por_bsod) {
            sem_wait(&sem_procesos_ready);
            if (shutdown_por_bsod) break;

            pthread_mutex_lock(&mutex_colas);
            t_pcb* pcb = list_remove(cola_ready, 0);
            pthread_mutex_unlock(&mutex_colas);
            if (pcb == NULL) continue;

            log_info(contexto->logger,"(%d) Llego el proceso a la cola de listos",pcb->pid);

            log_info(contexto->logger, "Esperando un cpu libre");
            sem_wait(&sem_cpus_libres);
            if (shutdown_por_bsod) break;

            int socket_cpu = (intptr_t) list_remove(cpus_libres, 0);
            t_cpu_usadas* info = malloc(sizeof(t_cpu_usadas));
            info->socket = socket_cpu;
            info->pid = pcb->pid;
            list_add(cpus_usadas, info);

            preparar_proceso(pcb, contexto->logger, socket_cpu);

            cambiar_estado(pcb, EXEC);

            // send_executar_proceso_en_cpu(socket_cpu, pcb->pid); // TODO: CPU

            log_info(contexto->logger,"Proceso enviado a ejecutar en la cpu");

            op_code codp;
            // recv(socket_cpu, &codp, sizeof(op_code), 0);  // TODO: CPU
            codp = SLEEP; // mock para pruebas

            resolver_syscall(codp, pcb, socket_cpu, contexto->logger);
        }
        break;

    case ALGORITMO_RR:
        while (!shutdown_por_bsod) {
            sem_wait(&sem_procesos_ready);
            if (shutdown_por_bsod) break;

            pthread_mutex_lock(&mutex_colas);
            t_pcb* pcb = list_remove(cola_ready, 0);
            pthread_mutex_unlock(&mutex_colas);
            if (pcb == NULL) continue;

            log_info(contexto->logger, "(%d) [RR] Llego el proceso a la cola de listos", pcb->pid);

            sem_wait(&sem_cpus_libres);
            if (shutdown_por_bsod) break;

            int socket_cpu = (intptr_t) list_remove(cpus_libres, 0);
            t_cpu_usadas* info = malloc(sizeof(t_cpu_usadas));
            info->socket = socket_cpu;
            info->pid = pcb->pid;
            list_add(cpus_usadas, info);

            preparar_proceso(pcb, contexto->logger, socket_cpu);

            cambiar_estado(pcb, EXEC);
            // send_executar_proceso_en_cpu(socket_cpu, pcb->pid); // TODO: CPU

            t_args_quantum* qa = malloc(sizeof(t_args_quantum));
            qa->pid    = pcb->pid;
            qa->cpu_fd = socket_cpu;
            pthread_t tid_quantum;
            pthread_create(&tid_quantum, NULL, thread_quantum, qa);
            pthread_detach(tid_quantum);

            op_code codp;
            recv(socket_cpu, &codp, sizeof(op_code), 0);

            if (codp == INTERRUPCION) {
                log_info(logger, "## (%d) - Desalojado por fin de quantum", pcb->pid);
                cambiar_estado(pcb, READY);
                sem_post(&sem_procesos_ready);
                // liberar_cpu hace add a cpus_libres + remove de cpus_usadas + sem_post.
                // Antes solo agregaba a cpus_libres, dejando huerfano el entry de cpus_usadas.
                liberar_cpu(socket_cpu);
            } else {
                resolver_syscall(codp, pcb, socket_cpu, contexto->logger);
            }
        }
        break;

    case ALGORITMO_CMN:
        log_warning(contexto->logger, "Algoritmo CMN no implementado en esta entrega");
        break;

    default:
        log_error(contexto->logger, "Algoritmo de planificacion no reconocido");
        break;
    }

    log_info(contexto->logger, "Planificador de corto plazo finalizado");
    return NULL;
}


t_pcb* preparar_proceso(t_pcb *pcb, t_log *logger, int socket){

    while(!pcb->ya_esta_inicializado && !shutdown_por_bsod){
        log_info(logger, "(%d) Solicitando inicialización en Memoria", pcb->pid);
        // send_init_proc(socket_kernel_memory, pcb->pid, pcb->path_proceso);
        int resultado = RESULTADO_EXITOSO; // Mock para entrega 2
        // recv_proceso_creado(socket_kernel_memory, &resultado);

        if (resultado == RESULTADO_EXITOSO) {
            pcb->ya_esta_inicializado = true;
        } else {
            // Memoria avisa que necesita compactar antes de poder crear el proceso.
            // Disparamos la compactacion y reintentamos el init_proc en la proxima iteracion.
            ejecutar_compactacion(logger, socket);
        }
    }
    return pcb;
}


void ejecutar_compactacion(t_log *logger, int socket){
    // Lock global: si dos hilos pidieron compactacion al mismo tiempo (dos
    // MEM_ALLOC concurrentes que fragmentan), el segundo espera a que el primero
    // termine. Cuando le toca, su proceso ya tiene memoria contigua y puede
    // saltarse la compactacion.
    pthread_mutex_lock(&mutex_compactacion);

    if (compactacion_en_curso) {
        pthread_mutex_unlock(&mutex_compactacion);
        log_info(logger, "## Compactacion ya en curso disparada por otro hilo, esperando...");
        return;
    }

    compactacion_en_curso = true;
    pthread_mutex_unlock(&mutex_compactacion);

    log_info(logger, "## Inicio de compactación");

    // Desalojamos a TODAS las CPUs (excepto la del proceso que dispara la
    // compactacion porque ya esta esperando).
    pthread_mutex_lock(&mutex_cpus);
    for (int i = 0; i < list_size(cpus_usadas); i++) {
        t_cpu_usadas* info = list_get(cpus_usadas, i);
        if (info->socket != socket) {
            // send_desalojo_cpu(info->socket, DESALOJO_COMPACTACION);
        }
    }
    pthread_mutex_unlock(&mutex_cpus);

    // TODO: en lugar de busy-wait, usar una condvar que se postee cuando
    // serverEscucha procesa el DESALOJO_COMPACTACION. Por ahora dejamos el
    // sleep para no romper lo que andaba.
    while (true) {
        pthread_mutex_lock(&mutex_cpus);
        int en_uso = list_size(cpus_usadas);
        pthread_mutex_unlock(&mutex_cpus);
        if (en_uso <= 1) break; // solo queda la que disparo la compactacion
        usleep(10000);
    }

    // send_compactar(socket_kernel_memory);
    // recv_compactacion_finalizada(socket_kernel_memory);

    log_info(logger, "## Fin de compactación");

    pthread_mutex_lock(&mutex_compactacion);
    compactacion_en_curso = false;
    pthread_mutex_unlock(&mutex_compactacion);
}



void resolver_syscall(op_code codp, t_pcb *pcb, int socket_cpu, t_log *logger){

    switch (codp)
    {
        case SLEEP:{
            int tiempo_durmiendo;
            int pid;

            // recv_sleep_cpu(socket_cpu, &pid, &tiempo_durmiendo);  // TODO: CPU

            cambiar_estado(pcb, BLOCK);

            pthread_t tid_proceso;
            pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
            pthread_detach(tid_proceso);

            pthread_mutex_lock(&mutex_io_sleep);
            // send_sleep(socket_io_sleep, pcb->pid, tiempo_durmiendo);  // TODO: CPU
            send_sleep(socket_io_sleep, pcb->pid, 500);
            pthread_mutex_unlock(&mutex_io_sleep);

            liberar_cpu(socket_cpu);
            break;
        }

        case STDIN:{
            int pid;
            int tamanio_a_leer;
            int direccion_logica;

            recv_stdin_o_stdout_cpu(socket_cpu, &pid, &tamanio_a_leer, &direccion_logica);

            pcb->direccion_logica = direccion_logica;

            cambiar_estado(pcb, BLOCK);

            pthread_t tid_proceso;
            pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
            pthread_detach(tid_proceso);

            pthread_mutex_lock(&mutex_io_stdin);
            send_stdin(socket_io_stdin, pcb->pid, tamanio_a_leer);
            pthread_mutex_unlock(&mutex_io_stdin);

            liberar_cpu(socket_cpu);
            break;
        }

        case STDOUT:{
            int pid;
            int tamanio_a_leer;
            int direccion_logica;

            recv_stdin_o_stdout_cpu(socket_cpu, &pid, &tamanio_a_leer, &direccion_logica);

            pcb->direccion_logica = direccion_logica;

            cambiar_estado(pcb, BLOCK);

            pthread_t tid_proceso;
            pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
            pthread_detach(tid_proceso);

            // STDOUT asincrono: el planificador no se queda bloqueado esperando
            // a memoria. Le pasamos el PID (no el puntero al PCB) para que si
            // el proceso termina mientras tanto, no toquemos memoria liberada.
            args_io_stdout* args_stdout = malloc(sizeof(args_io_stdout));
            args_stdout->pid = pcb->pid;
            args_stdout->direccion = direccion_logica;
            args_stdout->tamanio = tamanio_a_leer;
            args_stdout->logger = logger;

            pthread_t tid_stdout;
            pthread_create(&tid_stdout, NULL, hilo_asincrono_stdout, args_stdout);
            pthread_detach(tid_stdout);

            liberar_cpu(socket_cpu);
            break;
        }

        case EXIT_PROC:{
            int pid;
            // recv_exit_cpu(socket_cpu, &pid);  // TODO: CPU

            cambiar_estado(pcb, EXIT);

            // send_liberar_estructuras(socket_kernel_memory, pcb->pid);  // TODO: memoria
            // recv_liberar_estructuras_km(socket_kernel_memory, pcb->pid);

            log_info(logger, "## (%d) finalizó su ejecución con motivo de EXIT", pcb->pid);

            liberar_cpu(socket_cpu);
            break;
        }

        case MUTEX_CREATE:{
            int pid;
            char* nombre_mutex = NULL;
            t_mutex_scheduler* mutex;

            // recv_mutex_create_cpu(socket_cpu, &pid, &nombre_mutex);  // TODO: CPU
            // Mock provisorio hasta que CPU mande el nombre:
            nombre_mutex = strdup("mutex_mock");

            pthread_mutex_lock(&mutexs_mutex_scheduler);
            mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);
            if (mutex != NULL) {
                log_info(logger, "## El mutex con nombre %s ya se encuentra creado", nombre_mutex);
            } else {
                mutex = crear_mutex(nombre_mutex);
                list_add(mutexs_scheduler, mutex);
                log_info(logger, "## Se creo el mutex con el nombre %s", nombre_mutex);
            }
            pthread_mutex_unlock(&mutexs_mutex_scheduler);

            free(nombre_mutex);

            cambiar_estado(pcb, READY);
            sem_post(&sem_procesos_ready);
            liberar_cpu(socket_cpu);
            break;
        }

        case MUTEX_LOCK:{
            int pid;
            char* nombre_mutex = NULL;
            t_mutex_scheduler* mutex;

            // recv_mutex_lock_cpu(socket_cpu, &pid, &nombre_mutex);  // TODO: CPU
            nombre_mutex = strdup("mutex_mock");

            pthread_mutex_lock(&mutexs_mutex_scheduler);
            mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);
            if (mutex == NULL) {
                log_info(logger, "## El mutex con nombre %s no se encuentra creado", nombre_mutex);
                pthread_mutex_unlock(&mutexs_mutex_scheduler);
                cambiar_estado(pcb, READY);
                sem_post(&sem_procesos_ready);
            } else {
                if (mutex->pid_duenio_del_mutex == -1) {
                    mutex->pid_duenio_del_mutex = pcb->pid;
                    log_info(logger, "## (%d) Toma el Mutex %s", pcb->pid, mutex->nombre_mutex);
                    pthread_mutex_unlock(&mutexs_mutex_scheduler);

                    cambiar_estado(pcb, READY);
                    sem_post(&sem_procesos_ready);
                } else {
                    log_info(logger, "## El mutex se encuentra tomado por el proceso de pid (%d)", mutex->pid_duenio_del_mutex);
                    list_add(mutex->cola_de_procesos_bloqueados, pcb);
                    pthread_mutex_unlock(&mutexs_mutex_scheduler);

                    cambiar_estado(pcb, BLOCK);

                    pthread_t tid_proceso;
                    pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
                    pthread_detach(tid_proceso);
                }
            }

            free(nombre_mutex);
            liberar_cpu(socket_cpu);
            break;
        }

        case MUTEX_UNLOCK:{
            int pid;
            char* nombre_mutex = NULL;
            t_mutex_scheduler* mutex;

            // recv_mutex_unlock_cpu(socket_cpu, &pid, &nombre_mutex);  // TODO: CPU
            nombre_mutex = strdup("mutex_mock");

            pthread_mutex_lock(&mutexs_mutex_scheduler);
            mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);
            if (mutex == NULL) {
                log_info(logger, "## El mutex con nombre %s no se encuentra creado", nombre_mutex);
            } else if (mutex->pid_duenio_del_mutex == pcb->pid) {
                if (!list_is_empty(mutex->cola_de_procesos_bloqueados)) {
                    t_pcb* pcb_a_despertar = list_remove(mutex->cola_de_procesos_bloqueados, 0);
                    mutex->pid_duenio_del_mutex = pcb_a_despertar->pid;

                    if (pcb_a_despertar->estado == BLOCK) {
                        cambiar_estado(pcb_a_despertar, READY);
                    } else {
                        cambiar_estado(pcb_a_despertar, SUSP_READY);
                    }
                    sem_post(&sem_procesos_ready);
                } else {
                    mutex->pid_duenio_del_mutex = -1;
                }

                log_info(logger, "## (%d) Libera el Mutex %s", pcb->pid, mutex->nombre_mutex);

                cambiar_estado(pcb, READY);
                sem_post(&sem_procesos_ready);
            }
            pthread_mutex_unlock(&mutexs_mutex_scheduler);

            free(nombre_mutex);
            liberar_cpu(socket_cpu);
            break;
        }

        case MEM_ALLOC:{
            int tamanio_registro;
            int pid;

            // recv_mem_alloc_cpu(socket_cpu, &pid, &tamanio_registro);  // TODO: CPU

            int direccion_logica_nuevo_registro = -1;
            bool asignacion_exitosa = false;

            while (!asignacion_exitosa && !shutdown_por_bsod) {
                // direccion_logica_nuevo_registro = solicitar_memoria(socket_kernel_memory, pid, tamanio_registro);
                int resultado_memoria = RESULTADO_EXITOSO; // Mock entrega 2

                if (resultado_memoria == RESULTADO_EXITOSO) {
                    asignacion_exitosa = true;
                } else {
                    log_info(logger, "## Memoria fragmentada - Inicio compactación por MEM_ALLOC");
                    ejecutar_compactacion(logger, socket_cpu);
                }
            }

            // send_mem_alloqueada_cpu(socket_cpu, pid, direccion_logica_nuevo_registro);

            cambiar_estado(pcb, READY);
            sem_post(&sem_procesos_ready);
            liberar_cpu(socket_cpu);
            break;
        }

        case MEM_FREE:{
            int direccion_logica_a_liberar;
            int pid;

            recv_mem_free_cpu(socket_cpu, &pid, &direccion_logica_a_liberar);
            send_liberar_espacio_en_memoria(socket_kernel_memory, pid, direccion_logica_a_liberar);

            cambiar_estado(pcb, READY);
            sem_post(&sem_procesos_ready);
            liberar_cpu(socket_cpu);
            break;
        }

        case INIT_PROC:{
            int nuevo_pid;
            char* path = strdup("hola.txt");
            int prioridad = 0;
            t_pcb* nuevo_pcb;

            // recv_new_process_cpu(socket_cpu, &path, &prioridad);  // TODO: CPU
            log_info(logger, "## Llego un proceso con una prioridad (%d)", prioridad);

            pthread_mutex_lock(&pids);
            contador_pid++;
            nuevo_pid = contador_pid;
            pthread_mutex_unlock(&pids);

            nuevo_pcb = pcb_crear(nuevo_pid, path, prioridad);
            free(path); // pcb_crear hace strdup adentro, esta copia ya no la necesitamos

            pthread_mutex_lock(&mutex_colas);
            list_add(cola_new, nuevo_pcb);
            pthread_mutex_unlock(&mutex_colas);
            sem_post(&sem_procesos_new);

            cambiar_estado(pcb, READY);
            sem_post(&sem_procesos_ready);
            liberar_cpu(socket_cpu);
            break;
        }

        default:
            log_info(logger, "Operacion no valida: %d", codp);
            break;
    }
}


void* thread_quantum(void* args) {
    t_args_quantum* qa = (t_args_quantum*) args;
    int pid    = qa->pid;
    int cpu_fd = qa->cpu_fd;
    free(qa);

    usleep(obtener_rr_quantum() * 1000);

    pthread_mutex_lock(&mutex_colas);
    bool sigue_en_exec = (find_by_pid(cola_exec, pid) != NULL);
    pthread_mutex_unlock(&mutex_colas);

    if (sigue_en_exec) {
        log_info(logger, "## (%d) - Desalojado por fin de quantum", pid);
        op_code interrupcion = INTERRUPCION;
        send(cpu_fd, &interrupcion, sizeof(op_code), 0);
    }

    return NULL;
}


void *contador_de_tiempo_en_block(void* args){
    int pid = (intptr_t) args;

    usleep(obtener_suspension_timeout() * 1000);

    pthread_mutex_lock(&mutex_colas);
    t_pcb *pcb = find_by_pid(cola_block, pid);
    if (pcb != NULL) {
        sin_mutex_cambiar_estado(pcb, SUSP_BLOCK);
        // send_suspender_proceso(socket_kernel_memory, pcb->pid);
    }
    pthread_mutex_unlock(&mutex_colas);

    return NULL;
}


void *hilo_asincrono_stdout(void *args){
    args_io_stdout* a = (args_io_stdout*) args;
    int pid = a->pid;
    t_log* lg = a->logger;
    int direccion = a->direccion;
    int tamanio = a->tamanio;
    free(a); // copiamos lo que necesitamos y liberamos el contenedor temprano

    // 1. Pedir datos a Memoria. Esto puede bloquear, pero NO bloquea al planificador.
    char* datos = pedir_datos(socket_kernel_memory, pid, direccion, tamanio);

    // Fix del segfault: pedir_datos podia devolver basura/NULL si memoria no
    // contestaba (porque el recv interno fallaba y el char* quedaba sin
    // inicializar). Ahora chequeamos antes de tocarlo.
    if (datos == NULL) {
        log_warning(lg, "## (%d) STDOUT cancelado: memoria no respondio", pid);
        return NULL;
    }

    // 2. Enviar a la I/O bajo el mutex (solo una conexion STDOUT).
    pthread_mutex_lock(&mutex_io_stdout);
    send_stdout(socket_io_stdout, pid, datos);
    pthread_mutex_unlock(&mutex_io_stdout);

    free(datos);
    return NULL;
}


void liberar_cpu(int socket){
    pthread_mutex_lock(&mutex_cpus);
    list_add(cpus_libres, (void*)(intptr_t)socket);
    buscar_cpu_usada(socket);
    pthread_mutex_unlock(&mutex_cpus);

    sem_post(&sem_cpus_libres);
}


void buscar_cpu_usada(int socket){
    for (int i = 0; i < list_size(cpus_usadas); i++) {
        t_cpu_usadas* info = list_get(cpus_usadas, i);
        if (info->socket == socket) {
            list_remove(cpus_usadas, i);
            free(info);
            return;
        }
    }
}
