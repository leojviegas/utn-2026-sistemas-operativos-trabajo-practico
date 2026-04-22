#include "../include/main.h"


int main(int argc, char* argv[]) {
    saludar("kernel_scheduler");

    int socket_km = -1;
    int socket_servidor = -1;
    char* puerto_km;
    char* ip_km;

    /*--------------------LOGGER---------------------------*/

    t_log* logger;
  
    if(argc!=3){
        printf("Cantidad de parametros incorrecta");
        return EXIT_FAILURE;
    }

    /*---------------------CONFIG--------------------*/
  

    crear_config(argv[1]);
      logger = log_create("kernel_scheduler.log","kernel_scheduler",true,log_level_from_string(obtener_log_level()));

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

    /*---------------------CONEXION COMO CLIENTE (a KM)---------------------------*/
    log_info(logger, "Intentando conectarse al Kernel Memory en: %s, Puerto: %s", ip_km = obtener_ip_kernel_memory(), puerto_km = obtener_puerto_kernel_memory()) ;

    socket_km = crear_conexion(logger, "Kernel Memory", ip_km, puerto_km);

    if(socket_km != -1){
        op_code handshake_kernel = HANDSHAKE_KERNEL_SCHEDULER;
        send_mensaje_handshake(socket_km, handshake_kernel, 1);
        log_info(logger, "Handshake realizado con Kernel Memory");
    } else {
        log_error(logger, "Fallo al conectar con Kernel Memory");
    }

    /*---------------------LOGICA PRINCIPAL---------------------------*/
    // Aquí va la lógica del scheduler
    pthread_join(tid_servidor, NULL);

    liberar_conexiones(socket_servidor,socket_km,logger);

    return 0;
}
