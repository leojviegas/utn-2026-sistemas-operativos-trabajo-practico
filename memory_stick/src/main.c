#include "../include/main.h"

//Considerar que pueden haber varias CPUs funcionando a la vez (un memory stick puede estar conectado a varias CPU)
int main(int argc, char* argv[]) { // Debe iniciarse con ./bin/memory_stick [Archivo Config] [Tamaño]
    saludar("memory_stick");

    int socket_km= -1;
    int socket_km_push = -1;
    int socket_servidor = -1; //Con el que escuchar a los distintos CPUs
    t_memory_storage* storage = NULL;
    char* ip_ms;
    char* puerto_ms;
    char* ip_km;
    char* puerto_km;

    //Inicializo logger y config
    t_log* logger;

   

    //Comprobamos que se hayan pasado los parametros correctamente
    if(argc!=3){
        printf("Faltan parametros");
        terminar_programa(NULL, NULL, 0);
        return EXIT_FAILURE;
    }

    /*--------------------RESERVA DE MEMORIA---------------------------*/
    int tam_memoria = atoi(argv[2]); //Convierto el tamaño recibido en numero

    storage = crear_memory_storage(tam_memoria);
    if (storage == NULL) {
        printf("No se pudo reservar los %d bytes de memoria", tam_memoria);
        terminar_programa(NULL, NULL, 0);
        return EXIT_FAILURE;
    }


    /*--------------------CONFIG---------------------------*/
    crear_config(argv[1]);

    logger = log_create("memory_stick.log","memory_stick",true,log_level_from_string(obtener_log_level()));

    log_info(logger, "## Memory Stick de %d bytes conectada", tam_memoria);

    /*---------------------CONEXION COMO CLIENTE (a KM)---------------------------*/
    log_info(logger,"Intentando conectarse al KM en: %s, Puerto %s", ip_km = obtener_ip_kernel_memory(), puerto_km= obtener_puerto_kernel_memory());

    // 1. Connect REQ socket
    socket_km = crear_conexion(logger, "Kernel Memory (REQ)", obtener_ip_kernel_memory(), obtener_puerto_kernel_memory());
    if(socket_km != -1){
        log_info(logger, "## Conectado a Kernel Memory (canal peticiones)");
        send_handshake_memory_stick(socket_km, tam_memoria, obtener_ip_memory_stick(), obtener_puerto_memory_stick());

        // Recibir ID asignado por el KM
        int id_stick = -1;
        if (recv(socket_km, &id_stick, sizeof(int), 0) <= 0) {
            log_error(logger, "Fallo al recibir ID de Memory Stick de KM. Abortando.");
            close(socket_km);
            if (storage != NULL) storage->destruir(storage);
            return EXIT_FAILURE;
        }
        log_info(logger, "ID de Memory Stick asignado: %d", id_stick);

        // 2. Connect PUSH socket
        socket_km_push = crear_conexion(logger, "Kernel Memory (PUSH)", obtener_ip_kernel_memory(), obtener_puerto_kernel_memory());
        if (socket_km_push == -1) {
            log_error(logger, "Fallo al conectar con KM (PUSH). Abortando.");
            close(socket_km);
            if (storage != NULL) storage->destruir(storage);
            return EXIT_FAILURE;
        }
        log_info(logger, "## Conectado a Kernel Memory (canal notificaciones)");
        send_mensaje_handshake(socket_km_push, HANDSHAKE_MEMORY_STICK_PUSH, id_stick);

        // Iniciar hilo de escucha sobre el socket REQ
        t_args_kernel_memory* args_km = malloc(sizeof(t_args_kernel_memory));
        args_km->logger = logger;
        args_km->socket_km = socket_km;
        args_km->storage = storage;

        pthread_t tid_kernel_memory;
        if (pthread_create(&tid_kernel_memory, NULL, escuchar_kernel_memory, args_km) != 0){
            log_error(logger, "No se pudo crear hilo para escuchar Kernel Memory");
            free(args_km);
            if (storage != NULL) storage->destruir(storage);
            close(socket_km);
            close(socket_km_push);
            return EXIT_FAILURE;   
        }
        pthread_detach(tid_kernel_memory);
    } else {
        log_error(logger, "Fallo al conectar con KM. Abortando.");
        if (storage != NULL) storage->destruir(storage);
        return EXIT_FAILURE;
    }

    /*---------------------CONEXION COMO SERVIDOR---------------------------*/
    //iniciamos con el servidor con el nombre del mismo y la ip 
    // y puerto que tiene asociado.
    socket_servidor = inciarServidor(logger, "Memory Stick", ip_ms = obtener_ip_memory_stick(), puerto_ms= obtener_puerto_memory_stick());

    if (socket_servidor == -1) {
        log_error(logger, "Error al iniciar el servidor MS. Terminando programa...");
        if (storage != NULL) storage->destruir(storage);
        int sockets_a_cerrar[] = {socket_km, socket_km_push};
        terminar_programa(logger, sockets_a_cerrar, 2);
        return EXIT_FAILURE;
    }

    log_info(logger,"Servidor (MS) listo para recibir cliente");


    while(server_escuchar(logger,"Memory Stick",socket_servidor, storage));

    /*---------------------LIMPIEZA---------------------------*/
    if (storage != NULL) storage->destruir(storage);


    int sockets_a_cerrar[] = {socket_km, socket_km_push, socket_servidor};
    terminar_programa(logger, sockets_a_cerrar, 3);
    return 0;
}
