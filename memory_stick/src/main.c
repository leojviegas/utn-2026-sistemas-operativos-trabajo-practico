#include "../include/main.h"

//Considerar que pueden haber varias CPUs funcionando a la vez (un memory stick puede estar conectado a varias CPU)
int main(int argc, char* argv[]) { // Debe iniciarse con ./bin/memory_stick [Archivo Config] [Tamaño]
    saludar("memory_stick");

    int socket_km= -1;
    int socket_servidor = -1; //Con el que escuchar a los distintos CPUs
    void* espacio_memoria = NULL; //Inicializamos el puntero como NULL para evitar errores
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

    espacio_memoria = malloc(tam_memoria);

    if (espacio_memoria == NULL) { //Caso de error: hubo un error al intentar reservar el espacio en memoria
        printf("No se pudo reservar los %d bytes de memoria", tam_memoria);
        terminar_programa(NULL, NULL, 0);
        return EXIT_FAILURE;
    }


    /*--------------------CONFIG---------------------------*/
    //config = config_create(argv[1]);
    crear_config(argv[1]);

    logger = log_create("memory_stick.log","memory_stick",true,log_level_from_string(obtener_log_level()));

    log_info(logger, "## Memory Stick de %d bytes conectada", tam_memoria);

    /*---------------------CONEXION COMO CLIENTE (a KM)---------------------------*/
    log_info(logger,"Intentando conectarse al KM en: %s, Puerto %s", ip_km = obtener_ip_kernel_memory(), puerto_km= obtener_puerto_kernel_memory());

    socket_km= crear_conexion(logger, "Kernel Memory", obtener_ip_kernel_memory(), obtener_puerto_kernel_memory());

    if(socket_km != -1){ //Si crear_conexion no fallo
            op_code handshake_memory_stick = HANDSHAKE_MEMORY_STICK;
            send_mensaje_handshake(socket_km, handshake_memory_stick, tam_memoria);
    } else {
        log_error(logger, "Fallo al conectar con KM");
    }

    /*---------------------CONEXION COMO SERVIDOR---------------------------*/
    //iniciamos con el servidor con el nombre del mismo y la ip 
    // y puerto que tiene asociado.
    socket_servidor = inciarServidor(logger, "Memory Stick", ip_ms = obtener_ip_memory_stick(), puerto_ms= obtener_puerto_memory_stick());

    log_info(logger,"Servidor (MS) listo para recibir cliente");


    while(server_escuchar(logger,"Memory Stick",socket_servidor)); //TODO

    /*---------------------LIMPIEZA---------------------------*/
    free(espacio_memoria);


    int sockets_a_cerrar[] = {socket_km, socket_servidor};
    terminar_programa(logger, sockets_a_cerrar, 2);
    return 0;
}