#include "../include/serverEscucha.h"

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
            
            // Mandamos el tamaño maximo de segmento que espera la CPU
            int segment_max_size = obtener_segment_max_size();
            send(socket_cliente, &segment_max_size, sizeof(int), 0);
            break;
        }
        case HANDSHAKE_SWAP:{
            int dato;
            recv_mensaje_handshake(socket_cliente,&dato);
            log_info(logger,"## SWAP Conectada");
            break;
        }
        case FETCH_INSTRUCCION: {
            void* payload = obtener_payload(socket_cliente);
            if (payload == NULL) break;
            
            int offset = 0;
            uint32_t pid_fetch = obtener_un_entero(payload, &offset);
            uint32_t pc_fetch = obtener_un_entero(payload, &offset);
            destruir_payload(payload);
            
            log_info(logger, "Pedido de instruccion de PID: %u, PC: %u (MOCK)", pid_fetch, pc_fetch);
            
            // MOCK INSTRUCCION: Devolvemos una instrucción válida (por ej. SET) y luego EXIT para que termine.
            char* instruccion_mock = "SET EAX 1"; 
            if(pc_fetch > 0) instruccion_mock = "EXIT";
            
            send_mensajeConexion(socket_cliente, instruccion_mock);
            break;
        }
        case PEDIR_CONTEXTO: {
            void* payload = obtener_payload(socket_cliente);
            if (payload == NULL) break;
            
            int offset = 0;
            int pid_contexto = obtener_un_entero(payload, &offset);
            destruir_payload(payload);
            
            log_info(logger, "Pedido de contexto de PID: %d (MOCK)", pid_contexto);
            
            // MOCK CONTEXTO: Creamos un contexto vacío y lo enviamos
            t_contexto* contexto_mock = malloc(sizeof(t_contexto));
            memset(contexto_mock, 0, sizeof(t_contexto));
            contexto_mock->pid = pid_contexto;
            contexto_mock->pc = 0;
            contexto_mock->tabla_segmentos = list_create();
            
            enviar_contexto_a_memoria(socket_cliente, contexto_mock);
            
            list_destroy(contexto_mock->tabla_segmentos);
            free(contexto_mock);
            break;
        }
        case ACTUALIZAR_CONTEXTO: {
            void* payload = obtener_payload(socket_cliente);
            if(payload == NULL) break;
            
            int offset = 0;
            int size;
            
            uint32_t pid_recibido, pc_recibido;
            size = obtener_size(payload, &offset);
            memcpy(&pid_recibido, payload + offset, sizeof(uint32_t)); offset += size;
            size = obtener_size(payload, &offset);
            memcpy(&pc_recibido, payload + offset, sizeof(uint32_t)); offset += size;
            
            log_info(logger, "Actualizacion de contexto de PID: %u, PC: %u (MOCK)", pid_recibido, pc_recibido);
            
            destruir_payload(payload);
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

