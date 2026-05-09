#include "../include/main.h"

int main(int argc, char* argv[]) {
    saludar("io");

    int socket= -1;
    char* ip_ks;
    char* puerto_ks;
    char* tipo_io;
    /*--------------------LOGGER---------------------------*/

    //Inicializo las variables
    t_log* logger = NULL;



    if(argc!=3){ // Validamos parametros
        printf("Parametros incorrectos");
        ///terminar_programa(logger, config, socket);
        return EXIT_FAILURE;
    }

    tipo_io = argv[2];

     /*--------------------CONFIG---------------------------*/


    crear_config(argv[1]);

    logger = log_create("io.log","io",true,log_level_from_string(obtener_log_level()));

    log_info(logger, "IO: %s intentando conectar a IP: %s, puerto_ks: %s", tipo_io, ip_ks = obtener_ip_kernel_scheduler(), puerto_ks= obtener_puerto_kernel_scheduler());

    //Creo una conexion con el servidor, para eso paso el nombre del servidor,
    //la ip donde esta el servidor y el puerto de escucha del servidor.
    socket= crear_conexion(logger,"Kernel Scheduler",obtener_ip_kernel_scheduler(),obtener_puerto_kernel_scheduler());

    if(socket != -1){
        op_code handshake_kernel_io = HANDSHAKE_IO;
        send_mensaje_handshake(socket,handshake_kernel_io, 30);
        log_info(logger, "Conectado a Kernel Scheduler");

        manejar_ios(socket,tipo_io,logger);
    } else {
        log_error(logger, "Fallo al conectar a Kernel Scheduler");
    }

    //Usamos la funcion para el cierre exitoso
   // terminar_programa(logger, config, socket);


    int sockets_a_cerrar[] = {socket};
    terminar_programa(logger, sockets_a_cerrar, 1);

    return 0;
}
