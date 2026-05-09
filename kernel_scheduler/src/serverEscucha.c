#include "../include/serverEscucha.h"


static void procesarConexion(t_log *logger, char* server_name, int socket_cliente){
    op_code cop;

    while(socket_cliente != -1){
        if(recv(socket_cliente, &cop, sizeof(op_code), 0) != sizeof(op_code)){
            log_warning(logger, "El cliente se desconecto de %s", server_name);
            return;
        }

        switch(cop){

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

            /*----------------------------------------PROCESOS---------------------------------*/

            /*
            case NEW_PROCESS:{
                int pid;
                char* path;
                int prioridad;
                t_pcb* pcb;

                recv_new_process(socket_cliente, pid, path, prioridad);
                log_info(logger,"Llego un proceso con un pid: %d \n", pcb->pid);

                pcb = pcb_crear(pid, path, prioridad);
               
                pthread_mutex_lock(&mutex_colas);
                list_add(cola_new,pcb0);
                pthread_mutex_unlock(&mutex_colas);
                
                sem_post(&sem_procesos_new);
                
                break;
            }
             */

            /*-----------------------------------------------CPU--------------------------------*/

            case HANDSHAKE_CPU:{
                int id_cpu;
                recv_mensaje_handshake(socket_cliente,&id_cpu);
                log_info(logger, "## CPU %d Conectada al Kernel Scheduler", id_cpu);

                //Me guardo las cpus conectadas para que cuando llegue una nueva 
                //un proceso en la cola de listo la pueda usar
                
                list_add(cpus_libres, (void*)(intptr_t) socket_cliente);


                sem_post(&sem_cpus_libres);

                break;
            }
            //Aca podemos agregar nuevas conexiones por ejemplo, la de IO, siempre y cuando lo definamos en protocolos.h del utils
     
            /*----------------------------------------IO------------------------------------------*/


            case HANDSHAKE_IO:{
                int dato;
                //TODO: HACER UN HANDSHAKE PARA EL IOcd 
                
                recv_mensaje_handshake(socket_cliente,&dato);
                log_info(logger, "## IO Conectada al Kernel Scheduler");
                break;
            }
            
            case MENSAJE_STDIN:{
                char *mensaje;
                int pid;
                
                recv_mensaje_stdin(socket_cliente, &pid, &mensaje);
                log_info(logger,"Mensaje del STDIN: %s", mensaje);
                
                pthread_mutex_lock(&mutex_colas);
                t_pcb *pcb = find_by_pid(cola_block,pid);
                pthread_mutex_unlock(&mutex_colas);

               // send_datos_guardar_en_kernel_memory(socket_kernel_memory,pcb->pid,pcb->direccion_logica,mensaje); TODO: Le mandamos a memoria la direccion logica donde debe guardar el dato

                free(mensaje);
                break;
            }
            
            case FIN_IO:{
                int pid;


                recv_fin_io(socket_cliente, &pid);
                log_info(logger, "## (%d) finalizó IO y pasa a READY / SUSP. READY", pid);

                pthread_mutex_lock(&mutex_colas);
                t_pcb *pcb = find_by_pid(cola_block,pid); //Busco el pid, relacionado con el proceso que termino de hacer la I/O
                pthread_mutex_unlock(&mutex_colas);

                if(pcb !=NULL){
                    cambiar_estado(pcb,READY);
                    sem_post(&sem_procesos_ready);
                }else{
                    pcb = find_by_pid(cola_susp_block,pid);
                    if(pcb) cambiar_estado(pcb,SUSP_READY);
                    sem_post(&sem_procesos_susp_ready);
                }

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

