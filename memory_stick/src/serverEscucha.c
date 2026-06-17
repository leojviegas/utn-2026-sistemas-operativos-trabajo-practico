#include "../include/serverEscucha.h"

static void procesarConexion(char* server_name, int socket_cliente){
    op_code cop;

    while(socket_cliente != -1){ //Mantiene la conexion con el CPU especifico


        if(recv(socket_cliente, &cop,sizeof(op_code),0) != sizeof(op_code)){ //Si el cliente se desconecta
            log_warning(logger, "El cliente se desconecto de %s", server_name); //Logeo la desconexion
            return;
        }

            
        switch (cop)
        {
        case MENSAJE:
            char* id_cpu;

            if(!recv_mensajeConexion(socket_cliente,&id_cpu)){
                log_error(logger,"Fallo al recibir el handshake");
            } else{
                log_info(logger,"## CPU %s Conectada", id_cpu);
                free(id_cpu);
            }
            break;
        
        default:
            break;
        }
    }

    log_warning(logger, "El cliente se desconecto de %s server", server_name);
    return;
}


int server_escuchar(char* server_name,int socket_servidor){
    
    int cliente_fd = esperar_cliente(logger,server_name,socket_servidor);
    if (cliente_fd != -1) {
        procesarConexion(server_name,cliente_fd);
        return 1;
    }
    return 0; // Terminate loop if accept fails
}

