#include <utils/hello.h>
#include "../include/main.h"
#include "../include/serverEscucha.h"
#include <pthread.h>

int main(int argc, char* argv[]) {
    saludar("kernel_scheduler");

    int socket_km = -1;
    int socket_servidor = -1;
    char* puerto_km;
    char* ip_km;

    if(argc!=3){
        printf("Cantidad de parametros incorrecta");
        return EXIT_FAILURE;
    }

    /*---------------------CONFIG Y LOGGER--------------------*/
    crear_config(argv[1]);
    logger = log_create("kernel_scheduler.log","kernel_scheduler",true,log_level_from_string(obtener_log_level()));

    colas_inicializar();
    cpus_inicializar();
    mutexs_iniciar();
    iniciar_ios();
    inicializar_compactacion();

    /*---------------------CONEXION COMO SERVIDOR (CPU, IO)---------------------------*/
    socket_servidor = inciarServidor(logger, "Kernel Scheduler", obtener_ip_kernel_scheduler(), obtener_puerto_kernel_scheduler());

    if(socket_servidor == -1){
        log_error(logger, "No se pudo iniciar el servidor");
        return EXIT_FAILURE;
    }

    /*---------------------THREAD SERVIDOR---------------------------*/
    pthread_t tid_servidor;
    args_servidor contexto_servidor = {
        .logger = logger,
        .socket_servidor = socket_servidor,
        .server_name = "Kernel Scheduler"
    };

    if(pthread_create(&tid_servidor, NULL, servidor_escucha, &contexto_servidor) != 0){
        log_error(logger, "Error al crear thread servidor");
        return EXIT_FAILURE;
    }

    /*----------------------THREAD PLANIIFICACION LARGO PLAZO-------*/
    pthread_t tid_planificador_largo_plazo;
    args_planificador_largo_plazo contexto_planificador_largo_plazo = {
        .logger = logger
    };

    if(pthread_create(&tid_planificador_largo_plazo, NULL, planificador_largo_plazo, &contexto_planificador_largo_plazo) != 0){
        log_error(logger, "Error al crear thread planificador_largo_plazo");
        return EXIT_FAILURE;
    }

    /*----------------------THREAD PLANIIFICACION CORTO PLAZO-------*/

    pthread_t tid_planificador_corto_plazo;
    args_planificador_corto_plazo contexto_planificador_corto_plazo = {
        .logger = logger

    };

    if(pthread_create(&tid_planificador_corto_plazo, NULL, planificador_corto_plazo, &contexto_planificador_corto_plazo) != 0){
        log_error(logger, "Error al crear thread planificador_corto_plazo");
        return EXIT_FAILURE;
    }

    /*---------------------CONEXION COMO CLIENTE (a KM)---------------------------*/
    log_info(logger, "Intentando conectarse al Kernel Memory en: %s, Puerto: %s", ip_km = obtener_ip_kernel_memory(), puerto_km = obtener_puerto_kernel_memory());

    socket_km = crear_conexion(logger, "Kernel Memory", ip_km, puerto_km);

    socket_kernel_memory = socket_km;

    if(socket_km != -1){
        op_code handshake_kernel = HANDSHAKE_KERNEL_SCHEDULER;
        send_mensaje_handshake(socket_km, handshake_kernel, 1);
        log_info(logger, "## Conectado a Kernel Memory");
    } else {
        log_error(logger, "Fallo al conectar con Kernel Memory");
    }

    /*---------------------PROCESO INICIAL PID 0---------------------------*/
    
    
    /*--------------------MOCKEO DE PRUEBAS A MANOPLA :)----------------------------------------- */
    t_pcb* pcb0 = pcb_crear(0, argv[2], 0);

   // t_pcb* pcb1 = pcb_crear(1, argv[2], 2);



    pthread_mutex_lock(&mutex_colas);
    list_add(cola_new,pcb0);
    pthread_mutex_unlock(&mutex_colas);

    sem_post(&sem_procesos_new);

   /* pthread_mutex_lock(&mutex_colas);
    list_add(cola_new,pcb1);
    pthread_mutex_unlock(&mutex_colas);

    sem_post(&sem_procesos_new);*/

    /*
    list_add(cpus_libres, (void*)(intptr_t) 10);
    sem_post(&sem_cpus_libres);
    */

    // TODO: send_init_proc(socket_km, pcb0->pid, pcb0->path_proceso)
    // avisarle al KM que existe este proceso para que guarde su contexto inicial

    
/*--------------------MOCKEO DE PRUEBAS A MANOPLA :)----------------------------------------- */



    // TODO: sem_post(sem_hay_trabajo) para despertar al dispatcher

    /*---------------------LOGICA PRINCIPAL---------------------------*/
    pthread_join(tid_servidor, NULL);
    pthread_join(tid_planificador_largo_plazo, NULL);
    pthread_join(tid_planificador_corto_plazo, NULL);

    //liberar_conexiones(socket_servidor,socket_km,logger);
    int sockets_a_cerrar[] = {socket_km, socket_servidor};
    terminar_programa(logger, sockets_a_cerrar, 2);
    return 0;
}
