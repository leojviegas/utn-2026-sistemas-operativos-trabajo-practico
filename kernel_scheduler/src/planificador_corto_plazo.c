#include "../include/planificador_corto_plazo.h"

void *planificador_corto_plazo(void *args){
    
    args_planificador_corto_plazo *contexto = (args_planificador_corto_plazo*) args;

    log_info(contexto->logger,"GOla desde corto plazo");

    

    char* planificador = obtener_algoritmo_planificacion();

    if(strcmp(planificador,"FIFO") == 0){
        while (1)

        {
            log_info(contexto->logger,"Esperando para entrar a la cola de ready");
            sem_wait(&sem_procesos_ready);

            
            log_info(contexto->logger,"Entrando a la cola listos");
            pthread_mutex_lock(&mutex_colas); 
            t_pcb* pcb= list_remove(cola_ready,0);
            pthread_mutex_unlock(&mutex_colas);

            
            log_info(contexto->logger,"(%d) llego el proceso",pcb->pid);

            //send_init_proc(socket_kernel_memory,pcb)  //TODO: le mandamos el pcb a la memoria y que se encargue de guardar el contexto en memoria

            int resultado_segmento;

            //recv_proceso_creado(socket_kernel_memory,&pcb,&resultado_segmento) TODO: recibimos en el pcb cargado la direccion de memoria del contexto ya cargado

          
            
            if(resultado_segmento == RESULTADO_EXITOSO){
            /*    
                log_info(contexto->logger,"Esperando un cpu libre");

                sem_wait(&sem_cpus_libres); //Esperamos a que haya una cpu libre

                int socket_cpu = (intptr_t) list_remove(cpus_libres,0);

                cambiar_estado(pcb,EXEC);
                
               // send_executar_proceso_en_cpu(socket_cpu, pcb->estructuras, pcb->pid) TODO: mandamos el pcb con sus estructuras ya cargadas en memoria
                
                log_info(contexto->logger, "Proceso enviado a ejecutar en la cpu");


                op_code codp;

                //recv(socket_cpu, &codp, sizeof(op_code),0);  TODO: RECIBIMOS EL OP CODE DEL CPU DESPUES DE EJECUTAR LAS INSTRUCCIONES
 

                switch (codp)
                {
                case SLEEP:{
                    int tiempo_durmiendo;
                    int pid;
                    t_registros registros;


                    recv_sleep_cpu(socket_cpu,&pid,&registros, &tiempo_durmiendo); //TODO : recibo de la cpu los registros actualizados y el tiempo que debe dormir el proceso

                    //TODO MANEJAR EL TIEMPO QUE LLEVA EN BLOCK PARA PASARLO A SUSP_BLOCK

                    pcb->registros = registros;
                    cambiar_estado(pcb,BLOCK);

                    pthread_mutex_lock(&mutex_io_sleep);
                    send_sleep(socket_io_sleep,pcb->pid,tiempo_durmiendo); // le mando a la io lo qque tiene que hacer
                    pthread_mutex_unlock(&mutex_io_sleep);

                    sem_post(&sem_cpus_libres);

                    //El recv de fin_io esta en el serverEscucha.c

                    break;
                }
                case STDIN:{
                    int pid;
                    t_registros registros;
                    int tamanio_a_leer;
                    int direccion_logica;

                    recv_stdin_cpu(socket_cpu,&pid,&registros, &tamanio_a_leer, &direccion_logica); //TODO : recibo de la cpu los registros actualizados y el tamaño a leer en memoria y la direccion logica donde debo guardar ese dato

                    pcb->registros = registros;
                    pcb->direccion_logica = direccion_logica;

                    cambiar_estado(pcb,BLOCK);
                
                    pthread_mutex_lock(&mutex_io_stdin);
                    send_stdin(socket_io_stdin,pcb->pid,tamanio_a_leer);
                    pthread_mutex_unlock(&mutex_io_stdin);

                    sem_post(&sem_cpus_libres);

                    //EL recv del mensaje de la io esta en el serverEscucha.c
                    //El recv de fin_io esta en el serverEscucha.c

                    break;

                }

                case STDOUT:{
                    int pid;
                    t_registros registros;
                    int tamanio_a_leer;
                    int direccion_logica;

                    recv_stdin_cpu(socket_cpu,&pid,&registros, &tamanio_a_leer, &direccion_logica); //TODO : recibo de la cpu los registros a actualizar, el tamanio a leer y la direccion logica donde esta el dato a buscar en memoria

                    cambiar_estado(pcb,BLOCK);

                    char * datos_de_memoria = pedir_datos(socket_kernel_memory,pcb->pid,direccion_logica);

                    pthread_mutex_lock(&mutex_io_stdout);
                    send_stdin(socket_io_stdout,pcb->pid,tamanio_a_leer);
                    pthread_mutex_unlock(&mutex_io_stdout);

                    free(datos_de_memoria);
                    sem_post(&sem_cpus_libres);

                    break;

                    //El recv de fin_io esta en el serverEscucha.c

                }

                case DESALOJO:{
                    break;
                }

                default:
                    break;
                }

              
            

            */
            }else{
                log_info(contexto->logger,"## Inicio compactacion");

                //Aca notifico a las cpu del desalojo
                
                //recorro las listas de cpu y aviso a cada una que tiene que desalojar, entonces manda un mensaje de fin de ejecucion por desaolojo

                //Tendria que haber una lista con los procesos desalojados de las distintas cpus 

                //recv_fin_compactacion_kernel_memory();

                log_info(contexto->logger,"## Fin compactacion");

                //list_add_all(cola_ready,procesos_desalojados_por_compactacion);

            }

        }
        
    

    }else if (strcmp(planificador,"RR") == 0){

    }else if(strcmp(planificador,"CMN") == 0){

    }else{
        log_error(contexto->logger,"Planificacion no reconocida");
    }

    return NULL;
}