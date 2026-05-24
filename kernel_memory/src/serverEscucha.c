#include "../include/serverEscucha.h"
#include "../include/config_kernel_memory.h"

static void procesarConexion(t_log *logger, char* server_name, int socket_cliente){
    op_code cop;

    while(socket_cliente != -1){


        if(recv(socket_cliente, &cop,sizeof(op_code),0) != sizeof(op_code)){
            log_info(logger,"disconect");
            return;
        }
        //log_info(logger, "Codigo recibido: %d", cop);
            
        switch (cop)
        {
        case MENSAJE:
            char* mensaje;

            if(!recv_mensajeConexion(socket_cliente,&mensaje)){
               
                log_error(logger,"Fallo");
            }

            log_info(logger,"Me llego este mensaje %s\n",mensaje);

            free(mensaje);
            break;
        
        case HANDSHAKE_KERNEL_SCHEDULER:{
            int dato;
            recv_mensaje_handshake(socket_cliente,&dato);
            log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_cliente);
            break;
        }
        case HANDSHAKE_MEMORY_STICK:{
            int tamanio; 
            recv_mensaje_handshake(socket_cliente,&tamanio);
            log_info(logger, "## Memory Stick de %d bytes Conectada",tamanio);
            break;
        }
        case HANDSHAKE_CPU:{
            int id_cpu;
            recv_mensaje_handshake(socket_cliente,&id_cpu);
            log_info(logger,"## CPU %d Conectada",id_cpu);

            // La CPU necesita SEGMENT_MAX_SIZE para que la MMU pueda calcular
            // num_segmento y desplazamiento. Sin esto, no puede arrancar el
            // ciclo de instruccion.
            send_mensaje_handshake(socket_cliente, HANDSHAKE_CPU, obtener_segment_max_size());
            log_info(logger,"## Envio SEGMENT_MAX_SIZE=%d a CPU %d", obtener_segment_max_size(), id_cpu);
            break;
        }
        case HANDSHAKE_SWAP:{
            int dato;
            recv_mensaje_handshake(socket_cliente,&dato);
            log_info(logger,"## SWAP Conectada");
        }
        default:
            break;
        }
    }

    log_warning(logger, "El cliente se desconecto de %s server", server_name);
    return;
}



void* procesar_cliente(void* args){
    args_cliente *contexto = (args_cliente*) args;

    procesarConexion(contexto->logger, contexto->server_name, contexto->cliente_fd);

    close(contexto->cliente_fd);
    free(contexto);
    return NULL;
}

void* servidor_escucha(void* args){
    args_servidor *contexto = (args_servidor*) args;

    log_info(contexto->logger, "Servidor %s listo para recibir clientes", contexto->server_name);

    while(1){
        int cliente_fd = esperar_cliente(contexto->logger, contexto->server_name, contexto->socket_servidor);

        pthread_t tid_cliente;
        args_cliente *args_cli = malloc(sizeof(args_cliente));
        args_cli->logger = contexto->logger;
        args_cli->cliente_fd = cliente_fd;
        args_cli->server_name = contexto->server_name;

        if(pthread_create(&tid_cliente, NULL, procesar_cliente, args_cli) != 0){
            log_error(contexto->logger, "Error al crear thread para cliente");
            free(args_cli);
            close(cliente_fd);
        } else {
            pthread_detach(tid_cliente);
        }
    }

    return NULL;
}

