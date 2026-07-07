#include "../include/serverEscucha.h"
#include <utils/protocolos.h>
#include <pthread.h>

static bool procesarConexion(t_log *logger, char* server_name, int socket_cliente){
    op_code cop;

    while(socket_cliente != -1){
        if(recv(socket_cliente, &cop, sizeof(op_code), 0) != sizeof(op_code)){
            log_warning(logger, "El cliente se desconecto de %s", server_name);
            return false;
        }

        switch(cop){

            case STRUCT:{
                
                //prueba x;

               // recv_struct(socket_cliente, &x);

               // log_info(logger, "me llego %s y %d",x.b,x.a);

                break;
            }

            case MENSAJE:{
                char* mensaje = NULL;
                if(!recv_mensajeConexion(socket_cliente, &mensaje)){
                    log_error(logger, "Fallo al recibir mensaje");
                } else {
                    log_info(logger, "Mensaje recibido: %s", mensaje);
                }
                
                if (mensaje != NULL) {
                    free(mensaje);
                }
                break;
            }

            /*-----------------------------------------------CPU--------------------------------*/

            case HANDSHAKE_CPU:{
                int id_cpu;
                recv_mensaje_handshake(socket_cliente,&id_cpu);
                log_info(logger, "## CPU %d Conectada al Kernel Scheduler", id_cpu);

                //Me guardo las cpus conectadas para que cuando llegue una nueva 
                //un proceso en la cola de listo la pueda usar
                pthread_mutex_lock(&mutex_cpus);
                list_add(cpus_libres, (void*)(intptr_t) socket_cliente);
                pthread_mutex_unlock(&mutex_cpus);

                sem_post(&sem_cpus_libres);

                pthread_exit(NULL);
            }
            //Aca podemos agregar nuevas conexiones por ejemplo, la de IO, siempre y cuando lo definamos en protocolos.h del utils
     
            /*----------------------------------------IO------------------------------------------*/


            case HANDSHAKE_IO:{
                char* dato;
   
                recv_mensaje_handshake_io(socket_cliente,&dato);
                log_info(logger, "## IO Conectada al Kernel Scheduler %s",dato);

                guardar_socket_io(dato, socket_cliente);

                free(dato);
                break;
            }
            
            case MENSAJE_STDIN:{
                char *mensaje = NULL;
                int pid;
                
                recv_mensaje_stdin(socket_cliente, &pid, &mensaje);
                if (mensaje == NULL) {
                    log_warning(logger, "## (%d) STDIN recibido sin mensaje", pid);
                    break;
                }
                log_info(logger, "Mensaje del STDIN: %s", mensaje);
                
                pthread_mutex_lock(&mutex_colas);
                t_pcb *pcb = find_by_pid(cola_block, pid);
                pthread_mutex_unlock(&mutex_colas);

                if (pcb == NULL) {
                    log_warning(logger, "## (%d) STDIN recibido pero no se encontro PCB en BLOCK", pid);
                    free(mensaje);
                    break;
                }

                int tamanio_a_escribir = pcb->tamanio_io;

                pthread_mutex_lock(&mutex_km_req);
                send_guardar_dato_memoria(
                    socket_km_req,
                    pcb->pid,
                    pcb->direccion_fisica,
                    mensaje,
                    tamanio_a_escribir
                );

                obtener_op_code(socket_km_req);
                char* confirmacion = NULL;
                recv_mensajeConexion(socket_km_req, &confirmacion);
                pthread_mutex_unlock(&mutex_km_req);

                if (confirmacion != NULL) {
                    log_info(logger, "## (%d) STDIN escrito en memoria: %s", pid, confirmacion);
                    free(confirmacion);
                }

                free(mensaje);
                break;
            }
            
            case FIN_IO:{
                int pid;

                recv_fin_io(socket_cliente, &pid);
                log_info(logger, "## (%d) finalizó IO y pasa a READY / SUSP. READY", pid);

                pthread_mutex_lock(&mutex_colas);
                t_pcb *pcb = find_by_pid(cola_block, pid);
                if(pcb != NULL){
                    sin_mutex_cambiar_estado(pcb, READY, true);
                    pthread_mutex_unlock(&mutex_colas);
                    sem_post(&sem_procesos_ready);
                } else {
                    pcb = find_by_pid(cola_susp_block, pid);
                    if(pcb != NULL){
                        sin_mutex_cambiar_estado(pcb, SUSP_READY, false);
                        pcb->tiempo_en_suspension = time(NULL);
                        pthread_mutex_unlock(&mutex_colas);
                        sem_post(&sem_revisar_desuspension);
                    } else {
                        pthread_mutex_unlock(&mutex_colas);
                    }
                }

                break;

            }
            default:
                break;
        }
    }

    log_warning(logger, "El cliente se desconecto de %s server", server_name);
    return false;
}

void* procesar_cliente(void* args){
    args_cliente *contexto = (args_cliente*) args;

    bool keep_open = procesarConexion(contexto->logger, contexto->server_name, contexto->cliente_fd);

    if(!keep_open) {
        close(contexto->cliente_fd);
    }
    
    free(contexto);
    return NULL;
}

void* servidor_escucha(void* args){
    args_servidor *contexto = (args_servidor*) args;

    log_info(contexto->logger, "Servidor %s listo para recibir clientes", contexto->server_name);

    
    
    while(!kernel_apagado){
        int cliente_fd = esperar_cliente(contexto->logger, contexto->server_name, contexto->socket_servidor);

        if(kernel_apagado) break;
        if (cliente_fd == -1) {
            continue;
        }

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

void guardar_socket_io(char * tipo_io, int socket_cliente){

    if(strcmp(tipo_io,"SLEEP") == 0){
        socket_io_sleep =  socket_cliente;
    }else if(strcmp(tipo_io,"STDOUT") == 0){
        socket_io_stdout =  socket_cliente;
    }else if(strcmp(tipo_io, "STDIN") == 0){
        socket_io_stdin =  socket_cliente;
    }
}