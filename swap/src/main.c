#include "../include/main.h"

int main(int argc, char* argv[]) {
    saludar("swap");

    int socket_kernel_memory;
    /*--------------------LOGGER---------------------------*/

    t_log* logger;


    if(argc!=2){
        printf("Cantitad de parametros incorrectos");
     
        return EXIT_FAILURE;
    }

    /*---------------------CONFIG--------------------*/

    crear_config(argv[1]);

    logger = log_create("swap.log","swap",true,log_level_from_string(obtener_log_level()));

    socket_kernel_memory= crear_conexion(logger,"Kernel Memory",obtener_ip_kernel_memory(),obtener_puerto_kernel_memory());

    if(socket_kernel_memory != -1){
        op_code handshake_swap = HANDSHAKE_SWAP;
        send_mensaje_handshake(socket_kernel_memory,handshake_swap,1);
        log_info(logger, "Conectado a Kernel Memory");
    } else {
        log_error(logger, "Fallo al conectar a Kernel Memory");
    }

    log_destroy(logger);
    liberar_conexion(socket_kernel_memory);

    return 0;
}



  






