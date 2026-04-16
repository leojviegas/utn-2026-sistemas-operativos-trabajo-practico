#include <utils/hello.h>
#include "../include/main.h"





int main(int argc, char* argv[]) {
    saludar("kernel_scheduler");

    int socket_km;

    /*--------------------LOGGER---------------------------*/

    t_log* logger;


    if(argc!=3){
        printf("Cantitad de parametros incorrectos");
     
        return EXIT_FAILURE;
    }


    /*---------------------CONFIG--------------------*/
    crear_config(argv[1]);
    
    /*---------------------CREO EL LOGGER--------------------*/
    logger = log_create("kernel_scheduler.log","kernel_scheduler",true,log_level_from_string(obtener_log_level()));    

    socket_km= crear_conexion(logger,"Kernel Memory",obtener_ip_kernel_memory(),obtener_puerto_kernel_memory());
    
    op_code handshake_kernel = HANDSHAKE_KERNEL_SCHEDULER;

    send_mensaje_handshake(socket_km, handshake_kernel, 1);

    return 0;
}



