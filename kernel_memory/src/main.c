#include "../include/main.h"


int main(int argc, char* argv[]) {
    saludar("kernel_memory");

    t_log *logger;

    //iniciamos con el servidor con el nombre del mismo y la ip 
    // y puerto que tiene asociado.

    if(argc!=2){
        printf("Cantidad de parametros incorrecta");
    
        return EXIT_FAILURE;
    }


    crear_config(argv[1]);
    logger = log_create("kernel_memory.log","kernelMemory",1,log_level_from_string(obtener_log_level()));


    int socket_kernel_memory = inciarServidor(logger,"Kernel Memory", obtener_ip_kernel_memory(), obtener_puerto_kernel_memory());
    log_info(logger,"Servidor listo para recibir cliente");

    while(1){
      server_escuchar(logger,"Kernel memory",socket_kernel_memory);

    }

    liberar_conexion(socket_kernel_memory);
    log_destroy(logger);

    return 0;
}


