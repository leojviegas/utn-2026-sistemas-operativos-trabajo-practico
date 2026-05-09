#include "../include/main.h"
#include "../include/serverEscucha.h"
#include <pthread.h>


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

    int socket_kernel_memory = inciarServidor(logger,"Kernel Memory",  obtener_ip_kernel_memory(), obtener_puerto_kernel_memory());
  
    pthread_t tid_servidor;
    args_servidor contexto_servidor = {
        .logger = logger,
        .socket_servidor = socket_kernel_memory,
        .server_name = "Kernel Memory"
    };

    if(pthread_create(&tid_servidor, NULL, servidor_escucha, &contexto_servidor) != 0){
        log_error(logger, "Error al crear thread servidor");
        return EXIT_FAILURE;
    }

    /*---------------------LOGICA PRINCIPAL---------------------------*/
    pthread_join(tid_servidor, NULL);

    int sockets_a_cerrar[] = {socket_kernel_memory};
    terminar_programa(logger, sockets_a_cerrar, 1);

    return 0;
}