#include <utils/hello.h>

int main(int argc, char* argv[]) {
    saludar("swap");

    int socket_kernel_memory;
    char* puerto_kernel_memory;
    char* ip_kernel_memory;


    /*--------------------LOGGER---------------------------*/

    t_log* logger;
    t_config* config;

    logger = log_create("swap.log","swap",true,LOG_LEVEL_INFO);

    log_info(logger,"Hola soy un log");


    if(argc!=2){
        printf("Cantitad de parametros incorrectos");
     
        return EXIT_FAILURE;
    }

    /*---------------------CONFIG--------------------*/
    config = config_create(argv[1]);
    
    if(config==NULL){
        log_error(logger, "No se pudo leer el config");
        return EXIT_FAILURE;
    }

    /*---------------------CONEXION COMO CLIENTE (a KM)---------------------------*/
	ip_kernel_memory = config_get_string_value(config,"IP");
	puerto_kernel_memory = config_get_string_value(config,"PUERTO");

    socket_kernel_memory= crear_conexion(logger,"Kernel Memory",ip_kernel_memory,puerto_kernel_memory);

    return 0;
}



  






