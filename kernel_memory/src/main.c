#include <utils/hello.h>
#include "../include/main.h"


int main(int argc, char* argv[]) {
    saludar("kernel_memory");

    t_log *logger = log_create("kernel_memory.log","kernelMemory",1,LOG_LEVEL_DEBUG);
    t_config *config;
    char *puerto_kernel_memory;
    char *ip_kernel_memory;



    if(argc!=2){
        log_error(logger, "Cantidad de parametros incorrecta");
    
        return EXIT_FAILURE;
    }


     /*---------------------CONFIG--------------------*/
    config = config_create(argv[1]);
    if(config==NULL){
        log_error(logger, "No se pudo leer el config");
        return EXIT_FAILURE;
    }

    /*---------------------CONFIGURACION SERVIDOR (para escuchar CPU , SCHEDULER , STICKS , SWAP)---------------------------*/
    ip_kernel_memory = config_get_string_value(config,"IP");
    puerto_kernel_memory = config_get_string_value(config,"PUERTO");

    int socket_kernel_memory = inciarServidor(logger,"Kernel Memory", ip_kernel_memory, puerto_kernel_memory);
    log_info(logger,"Servidor listo para recibir cliente");

    /*---------------------CONEXION COMO SERVIDOR (CPU, SCHEDULER , STICKS , SWAP)---------------------------*/

    

    while(1){
      server_escuchar(logger,"Kernel memory",socket_kernel_memory);

    }

    return 0;
}


