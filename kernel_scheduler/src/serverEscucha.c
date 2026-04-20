#include "../include/serverEscucha.h"
#include <utils/protocolos.h>


static void procesarConexion(t_log *logger, char* server_name, int socket_cliente){
    op_code cop;

    while(socket_cliente != -1){
        if(recv(socket_cliente, &cop, sizeof(op_code), 0) != sizeof(op_code)){
            log_warning(logger, "El cliente se desconecto de %s", server_name);
            return;
        }

        switch(cop){
            case HANDSHAKE_CPU:{
                int id_cpu;
                recv(socket_cliente, &id_cpu, sizeof(int), 0);
                log_info(logger, "## CPU %d Conectada al Kernel Scheduler", id_cpu);
                break;
            }
            //Aca podemos agregar nuevas conexiones por ejemplo, la de IO, siempre y cuando lo definamos en protocolos.h del utils
            case MENSAJE:{
                char* mensaje;
                if(!recv_mensajeConexion(socket_cliente, &mensaje)){
                    log_error(logger, "Fallo al recibir mensaje");
                } else {
                    log_info(logger, "Mensaje recibido: %s", mensaje);
                    free(mensaje);
                }
                break;
            }
            case HANDSHAKE_IO:{
                int dato;
                recv(socket_cliente, &dato, sizeof(int), 0);
                log_info(logger, "## IO Conectada al Kernel Scheduler");
                break;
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

        // Crear thread para cada cliente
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
            pthread_detach(tid_cliente); // No bloqueamos esperando que termine
        }
    }

    return NULL;
}
