#include "../include/planificador_corto_plazo.h"

static uint64_t contador_dispatch_id = 0; //Usado para asignar valor de dispatches a nuestros procesos
static uint64_t contador_block_id = 0; //Usado para asignar id de blocks en nuestros procesos

void *planificador_corto_plazo(void *args){

    args_planificador_corto_plazo *contexto = (args_planificador_corto_plazo*) args;

    switch (obtener_algoritmo_planificacion()) {

    case ALGORITMO_FIFO:
        while (1) {
        sem_wait(&sem_procesos_ready);

        if(kernel_apagado) break; 

        pthread_mutex_lock(&mutex_colas);
        t_pcb* pcb = list_remove(cola_ready, 0);
        pthread_mutex_unlock(&mutex_colas);

        log_info(contexto->logger,"(%d) Llego el proceso a la cola de listos",pcb->pid);

        pcb = iniciarPcb(pcb, contexto->logger);

        log_info(contexto->logger, "Esperando un cpu libre");
        sem_wait(&sem_cpus_libres); // Esperamos a que haya una cpu libre

        if(kernel_apagado) break; 

        pthread_mutex_lock(&mutex_colas);
        int socket_cpu = tomar_cpu_para_pcb(pcb, NULL);
        sin_mutex_cambiar_estado(pcb, EXEC, false);
        pthread_mutex_unlock(&mutex_colas);


        send_executar_proceso_en_cpu(socket_cpu, pcb->pid); // TODO: Que lo implemente CPU

        log_info(contexto->logger,"Proceso enviado a ejecutar en la cpu");

        t_args_ejecucion* args_exec = malloc(sizeof(t_args_ejecucion));
        args_exec->pcb = pcb;
        args_exec->socket_cpu = socket_cpu;
        args_exec->logger = contexto->logger;

        pthread_t tid_exec;
        pthread_create(&tid_exec, NULL, atender_ejecucion_proceso, args_exec);
        pthread_detach(tid_exec);
    }   
    break;

    case ALGORITMO_RR:
        while (1) {
            sem_wait(&sem_procesos_ready);

            if(kernel_apagado) break;

            pthread_mutex_lock(&mutex_colas);
            t_pcb* pcb = list_remove(cola_ready, 0);
            pthread_mutex_unlock(&mutex_colas);

            log_info(contexto->logger, "(%d) [RR] Llego el proceso a la cola de listos", pcb->pid);

            pcb = iniciarPcb(pcb, contexto->logger);     

            sem_wait(&sem_cpus_libres);
            uint64_t dispatch_id;
            
            pthread_mutex_lock(&mutex_colas);
            int socket_cpu = tomar_cpu_para_pcb(pcb, &dispatch_id);
            sin_mutex_cambiar_estado(pcb, EXEC, false);
            pthread_mutex_unlock(&mutex_colas);

            send_executar_proceso_en_cpu(socket_cpu, pcb->pid); // TODO: CPU

            t_args_quantum* qa = malloc(sizeof(t_args_quantum));
            qa->pid = pcb->pid;
            qa->cpu_fd = socket_cpu;
            qa->dispatch_id = dispatch_id;
            pthread_t tid_quantum;
            pthread_create(&tid_quantum, NULL, thread_quantum, qa);
            pthread_detach(tid_quantum);

            t_args_ejecucion* args_exec = malloc(sizeof(t_args_ejecucion));
            args_exec->pcb = pcb;
            args_exec->socket_cpu = socket_cpu;
            args_exec->logger = contexto->logger;

            pthread_t tid_exec;
            pthread_create(&tid_exec, NULL, atender_ejecucion_proceso, args_exec);
            pthread_detach(tid_exec);
        }
        break;

    case ALGORITMO_CMN:
        while(!kernel_apagado){
            sem_wait(&sem_procesos_ready);
            if (kernel_apagado) break;

            sem_wait(&sem_cpus_libres);
            if(kernel_apagado) continue;

            pthread_mutex_lock(&mutex_colas);
            t_pcb* pcb = cmn_obtener_siguiente();
            pthread_mutex_unlock(&mutex_colas);

            if (pcb == NULL) {
                sem_post(&sem_cpus_libres);
                continue;
            }
            char* algoritmo_cola = obtener_algoritmo_cola(pcb->temp_prioridad);
            if (algoritmo_cola == NULL) {
                log_error(contexto->logger,
                    "## (%d) No se puede planificar en CMN: prioridad %d fuera de rango",
                    pcb->pid,
                    pcb->temp_prioridad
                );

                if (pcb->ya_esta_inicializado) { //si vamos a matar el proceso por no tener configurado, que libere la estructura de este pcb
                    pthread_mutex_lock(&mutex_km_req); //muy poco probable que se entre alguna vez por aca, pero mejor tenerlo
                    send_liberar_estructuras(socket_km_req, pcb->pid);
                    pthread_mutex_unlock(&mutex_km_req);
                }

                cambiar_estado(pcb, EXIT, false);
                sem_post(&sem_cpus_libres);
                continue;
            }
            log_info(contexto->logger, "(%d) [CMN] Cola prioridad %d - Algoritmo: %s",
                pcb->pid,
                pcb->temp_prioridad,
                algoritmo_cola
            );

            pcb = iniciarPcb(pcb, contexto->logger);

            uint64_t dispatch_id;
            
            pthread_mutex_lock(&mutex_colas);
            int socket_cpu = tomar_cpu_para_pcb(pcb, &dispatch_id);
            sin_mutex_cambiar_estado(pcb, EXEC, false);
            pthread_mutex_unlock(&mutex_colas);

            send_executar_proceso_en_cpu(socket_cpu, pcb->pid);

            //Lanzamos quantum si esta cola tiene RR
            if(strcmp(algoritmo_cola,"RR") == 0) {
                t_args_quantum* qa = malloc(sizeof(t_args_quantum));
                qa->pid = pcb->pid;
                qa->cpu_fd = socket_cpu;
                qa->dispatch_id = dispatch_id;
                pthread_t tid_quantum;
                pthread_create(&tid_quantum,NULL, thread_quantum,qa);
                pthread_detach(tid_quantum);
            }

            t_args_ejecucion* args_exec = malloc(sizeof(t_args_ejecucion));
            args_exec->pcb = pcb;
            args_exec->socket_cpu = socket_cpu;
            args_exec->logger = contexto->logger;

            pthread_t tid_exec;
            pthread_create(&tid_exec, NULL, atender_ejecucion_proceso, args_exec);
            pthread_detach(tid_exec);
        }
        break;

    default:
        log_error(contexto->logger, "Algoritmo de planificacion no reconocido");
        break;
    }

    log_warning(contexto->logger, "Planificador de corto plazo finalizado");
    return NULL;
}

void* atender_ejecucion_proceso(void* args) {
    t_args_ejecucion* args_exec = (t_args_ejecucion*) args;
    t_pcb* pcb = args_exec->pcb;
    int socket_cpu = args_exec->socket_cpu;
    t_log* logger = args_exec->logger;

    op_code codp;
    int bytes_recv = recv(socket_cpu, &codp, sizeof(op_code), 0);

    if (bytes_recv <= 0) {
        log_warning(logger, "La CPU (socket %d) se desconectó o hubo un error en la recepción", socket_cpu);
        liberar_cpu(socket_cpu);
        cambiar_estado(pcb, EXIT, false);
        free(args_exec);
        return NULL;
    }

    int vuelve_a_ejecutar = 1;
    while (vuelve_a_ejecutar && !kernel_apagado) {
        if (codp == INTERRUPCION) {
            uint32_t pid_recibido;
            recv_desalojo_quantum(socket_cpu, &pid_recibido);
            log_info(logger, "## (%d) - Desalojado por fin de quantum", pcb->pid);

            cambiar_estado(pcb, READY, false);
            liberar_cpu(socket_cpu);
            sem_post(&sem_procesos_ready);
            vuelve_a_ejecutar = 0;
        }
        else if (codp == DESALOJO_PRIORIDAD){
            uint32_t pid_recibido;
            recv_desalojo_prioridad(socket_cpu, &pid_recibido);

            log_debug(logger,
                "CPU confirmó desalojo por prioridad del PID %d", //no le damos el formato de siempre porque no es un log obligatorio, y si le damos ese puede confundirse con uno, que no seguiria el formato pedido
                pcb->pid
            );

            cambiar_estado(pcb, READY, false);
            liberar_cpu(socket_cpu);
            sem_post(&sem_procesos_ready);
            vuelve_a_ejecutar = 0;
        }
        else {
            vuelve_a_ejecutar = resolver_syscall(codp, pcb, socket_cpu, logger);
            if (vuelve_a_ejecutar && !kernel_apagado) {
                if (recv(socket_cpu, &codp, sizeof(op_code), 0) <= 0) {
                    log_warning(logger, "La CPU (socket %d) se desconectó durante la ejecución", socket_cpu);
                    liberar_cpu(socket_cpu);
                    cambiar_estado(pcb, EXIT, false);
                    vuelve_a_ejecutar = 0;
                }
            }
        }
    }

    free(args_exec);
    return NULL;
}


int resolver_syscall(op_code codp, t_pcb *pcb, int socket_cpu, t_log *logger){
    
 switch (codp)
                {
                    case SLEEP:{
                        int tiempo_durmiendo;
                        int pid_cpu;                                          

                        recv_sleep_cpu(socket_cpu, &pid_cpu, &tiempo_durmiendo); 

                        log_info(logger,"## (%d) - Solicitó syscall: SLEEP", pid_cpu); 

                        pthread_mutex_lock(&mutex_colas);
                        sin_mutex_cambiar_estado(pcb, BLOCK, false);
                        pcb->block_id = ++contador_block_id;
                        uint64_t my_block_id_sleep = pcb->block_id;
                        pthread_mutex_unlock(&mutex_colas);

                        //Controlo el tiempo que el proceso se encuentra bloqueado, dado por archivo
                        //Si lo supero se suspende el proceso
                        pthread_t tid_proceso;
                        t_args_block* args_block = malloc(sizeof(t_args_block));
                        args_block->pid = pcb->pid;
                        args_block->block_id = my_block_id_sleep;
                        pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, args_block);
                        pthread_detach(tid_proceso);


                        pthread_mutex_lock(&mutex_io_sleep);

                        send_sleep(socket_io_sleep,pcb->pid,tiempo_durmiendo); // le mando a la io lo qque tiene que hacer
                        //send_sleep(socket_io_sleep,pcb->pid,500);

                        pthread_mutex_unlock(&mutex_io_sleep);

                        liberar_cpu(socket_cpu);

                   

                        //El recv de fin_io esta en el serverEscucha.c

                        return 0;
                    }
               
                    case STDIN:{
                        int pid;
                        int tamanio_a_leer;
                        int direccion_fisica;

                        recv_stdin_o_stdout_cpu(socket_cpu,&pid,&tamanio_a_leer, &direccion_fisica); //TODO : recibo de la cpu los registros actualizados y el tamaño a leer en memoria y la direccion logica donde debo guardar ese dato
                    
                        log_info(logger,"## (%d) - Solicitó syscall: STDIN", pid);

                        pcb->direccion_fisica = direccion_fisica;
                        pcb->tamanio_io = tamanio_a_leer;

                        pthread_mutex_lock(&mutex_colas);
                        sin_mutex_cambiar_estado(pcb, BLOCK, false);
                        pcb->block_id = ++contador_block_id;
                        uint64_t my_block_id_stdin = pcb->block_id;
                        pthread_mutex_unlock(&mutex_colas);

                        pthread_t tid_proceso;
                        t_args_block* args_block = malloc(sizeof(t_args_block));
                        args_block->pid = pcb->pid;
                        args_block->block_id = my_block_id_stdin;
                        pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, args_block);
                        pthread_detach(tid_proceso);


                        pthread_mutex_lock(&mutex_io_stdin);

                        send_stdin(socket_io_stdin,pcb->pid,tamanio_a_leer);
                        //send_stdin(socket_io_stdin,pcb->pid,sizeof(char)*4);
                        
                        pthread_mutex_unlock(&mutex_io_stdin);
                        
                        liberar_cpu(socket_cpu);

                        //EL recv del mensaje de la io esta en el serverEscucha.c
                        //El recv de fin_io esta en el serverEscucha.c

                        return 0;

                    }
                
                    case STDOUT:{
                        int pid;
                        int tamanio_a_leer;
                        int direccion_fisica;

                        recv_stdin_o_stdout_cpu(socket_cpu,&pid, &tamanio_a_leer, &direccion_fisica); //TODO : recibo de la cpu los registros a actualizar, el tamanio a leer y la direccion logica donde esta el dato a buscar en memoria
                        

                        log_info(logger,"## (%d) - Solicitó syscall: STDOUT", pid);

                        pcb->direccion_fisica = direccion_fisica;

                        pthread_mutex_lock(&mutex_colas);
                        sin_mutex_cambiar_estado(pcb, BLOCK, false);
                        pcb->block_id = ++contador_block_id;
                        uint64_t my_block_id_stdout = pcb->block_id;
                        pthread_mutex_unlock(&mutex_colas);

                        pthread_t tid_proceso;
                        t_args_block* args_block = malloc(sizeof(t_args_block));
                        args_block->pid = pcb->pid;
                        args_block->block_id = my_block_id_stdout;
                        pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, args_block);
                        pthread_detach(tid_proceso);

                        args_io_stdout *args_stdout = malloc(sizeof(args_io_stdout));
                        args_stdout->pid = pcb->pid;
                        args_stdout->direccion = direccion_fisica;
                        args_stdout->tamanio = tamanio_a_leer;
                        args_stdout->logger = logger;


                        pthread_t tid_stdout;
                        pthread_create(&tid_stdout, NULL, hilo_asincrono_stdout, args_stdout);
                        pthread_detach(tid_stdout);

                        liberar_cpu(socket_cpu);

                        return 0;

                        //El recv de fin_io esta en el serverEscucha.c
                    }
                   
                    case PROCESS_EXIT:{

                        int pid;

                        if (!recv_exit_cpu(socket_cpu, &pid) || kernel_apagado) {
                            return 0;
                        }

                        log_info(logger,"## (%d) - Solicitó syscall: PROCESS_EXIT", pid);
                        log_info(logger, "## (%d) finalizó su ejecución con motivo de EXIT", pid);

                        cambiar_estado(pcb,EXIT, false);

                        pthread_mutex_lock(&mutex_km_req);
                        send_liberar_estructuras(socket_km_req, pcb->pid); //TODO Por lado de memoria
                        pthread_mutex_unlock(&mutex_km_req);

                        liberar_cpu(socket_cpu);

                        //pcb_destruir(pcb);

                        sem_post(&sem_revisar_desuspension);

                        return 0;
                    }

                    case PROCESS_EXIT_SEGFAULT:{

                        int pid;

                        if (!recv_exit_segfault_cpu(socket_cpu, &pid) || kernel_apagado) {
                            return 0;
                        }

                        log_info(logger,"## (%d) - Solicitó syscall: PROCESS_EXIT", pid);
                        log_info(logger, "## (%d) finalizó su ejecución con motivo de Error: Segmentation Fault (SEG_FAULT)", pid);

                        cambiar_estado(pcb,EXIT, false);

                        pthread_mutex_lock(&mutex_km_req);
                        send_liberar_estructuras(socket_km_req, pcb->pid); //TODO Por lado de memoria
                        pthread_mutex_unlock(&mutex_km_req);

                        liberar_cpu(socket_cpu);

                        //pcb_destruir(pcb);

                        sem_post(&sem_revisar_desuspension);

                        return 0;
                    }


                    case MUTEX_CREATE:{
                        
                        int pid;
                        char*nombre_mutex;
                        //char*nombre_mutex = strdup("mutex-1");
                        t_mutex_scheduler* mutex;

                        recv_mutex_create_cpu(socket_cpu, &pid, &nombre_mutex); //TODO, por lado de cpu

                        log_info(logger,"## (%d) - Solicitó syscall: MUTEX_CREATE", pid);

                        pthread_mutex_lock(&mutexs_mutex_scheduler);
                        mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);

                        if(mutex != NULL){
                            log_info(logger,"##El mutex con nombre %s ya se encuentra creado",nombre_mutex);
                            pthread_mutex_unlock(&mutexs_mutex_scheduler);

                        }else{                            
                            mutex = crear_mutex(nombre_mutex);                            
                            list_add(mutexs_scheduler,mutex);
                            pthread_mutex_unlock(&mutexs_mutex_scheduler);

                            log_info(logger,"##Se creo el mutex con el nombre %s",nombre_mutex);
                        }

                        free(nombre_mutex);

                        //cambiar_estado(pcb,READY, false);
                        //sem_post(&sem_procesos_ready);

                        //liberar_cpu(socket_cpu);

                        send_executar_proceso_en_cpu(socket_cpu,pcb->pid);

                        return 1;
                    }

                    case MUTEX_LOCK:{

                        int pid;
                        char*nombre_mutex;
                        t_mutex_scheduler* mutex;

                        recv_mutex_lock_cpu(socket_cpu, &pid, &nombre_mutex);

                        log_info(logger,"## (%d) - Solicitó syscall: MUTEX_LOCK", pid);


                        pthread_mutex_lock(&mutexs_mutex_scheduler);
                        mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);

                        if(mutex == NULL){
                            log_info(logger,"##El mutex con nombre %s no se encuentra creado",nombre_mutex);
                            pthread_mutex_unlock(&mutexs_mutex_scheduler);

                        }else{

                            if(mutex->pid_duenio_del_mutex == -1){ //no tiene dueño, lo puede tomar
                                mutex->pid_duenio_del_mutex = pcb->pid;
                                log_info(logger," ## (%d) Toma el Mutex %s",pcb->pid,mutex->nombre_mutex);
                                pthread_mutex_unlock(&mutexs_mutex_scheduler);

                                //cambiar_estado(pcb,READY, false);
                                //sem_post(&sem_procesos_ready);
                                send_executar_proceso_en_cpu(socket_cpu,pcb->pid);
                                free(nombre_mutex);
                                return 1;

                            }else{ //el mutex ya tiene dueño, tiene que esperar
                                int pid_duenio = mutex->pid_duenio_del_mutex;

                                log_info(logger,
                                    "## El mutex se encuentra tomado por el proceso de pid (%d)",
                                    mutex->pid_duenio_del_mutex
                                );

                                mutex->agregar_bloqueado(mutex, pcb);
                                pthread_mutex_unlock(&mutexs_mutex_scheduler);

                                pthread_mutex_lock(&mutex_colas);
                                t_pcb* pcb_duenio = find_by_pid_en_colas(pid_duenio);
                                if(pcb_duenio == NULL){
                                    log_warning(logger,
                                        "No se encontro el PCB duenio del mutex %s con PID %d",
                                        nombre_mutex,
                                        pid_duenio
                                    );
                                }
                                else if(pcb_duenio->estado == EXIT){
                                    log_warning(logger,
                                        "El PCB duenio del mutex %s con PID %d ya esta en EXIT",
                                        nombre_mutex,
                                        pid_duenio
                                    );
                                }
                                else if(pcb->temp_prioridad < pcb_duenio->temp_prioridad){ //mientras espera, le asignamos a quien esta usando el mutex la prioridad mayor que tiene quien esta esperando
                                    int prioridad_anterior = pcb_duenio->temp_prioridad;

                                    pcb_duenio->set_temp_prioridad(pcb_duenio, pcb->temp_prioridad, logger);

                                    reubicar_pcb_ready_por_prioridad(pcb_duenio, prioridad_anterior, true);

                                }
                                pthread_mutex_unlock(&mutex_colas);

                                pthread_mutex_lock(&mutex_colas);
                                sin_mutex_cambiar_estado(pcb, BLOCK, false);
                                pcb->block_id = ++contador_block_id;
                                uint64_t my_block_id_mutex = pcb->block_id;
                                pthread_mutex_unlock(&mutex_colas);

                                pthread_t tid_proceso;
                                t_args_block* args_block = malloc(sizeof(t_args_block));
                                args_block->pid = pcb->pid;
                                args_block->block_id = my_block_id_mutex;
                                pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, args_block);
                                pthread_detach(tid_proceso);
                            }


                        }   

                        liberar_cpu(socket_cpu);

                        free(nombre_mutex);

                        return 0;                         

                    }

                    case MUTEX_UNLOCK:{
                        
                        int pid;
                        char*nombre_mutex;
                        t_mutex_scheduler* mutex;

                        recv_mutex_unlock_cpu(socket_cpu, &pid, &nombre_mutex);

                        log_info(logger,"## (%d) - Solicitó syscall: MUTEX_UNLOCK", pid);

                        pthread_mutex_lock(&mutexs_mutex_scheduler);
                        mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);

                          if(mutex == NULL){
                            log_info(logger,"##El mutex con nombre %s no se encuentra creado",nombre_mutex);
                          }else{

                            if(mutex->pid_duenio_del_mutex == pcb->pid){
                                t_pcb *pcb_a_despertar = mutex->remover_siguiente_bloqueado(mutex);
                                if(pcb_a_despertar == NULL){
                                    mutex->pid_duenio_del_mutex = -1;
                                }
                                else{
                                    mutex->pid_duenio_del_mutex = pcb_a_despertar->pid;

                                    if(pcb_a_despertar->estado == BLOCK){
                                        cambiar_estado(pcb_a_despertar,READY, true);
                                        sem_post(&sem_procesos_ready);
                                    }else{
                                        cambiar_estado(pcb_a_despertar,SUSP_READY, false);
                                        pcb_a_despertar->tiempo_en_suspension = time(NULL);
                                        sem_post(&sem_revisar_desuspension);
                                    }
                                }

                                int nueva_prioridad = mutex_calcular_prioridad_heredada(
                                    mutexs_scheduler,
                                    pcb->pid,
                                    pcb->prioridad
                                );
                                
                                pcb->set_temp_prioridad(pcb, nueva_prioridad, logger);

                                log_info(logger,"## (%d) Libera el Mutex %s",pcb->pid,mutex->nombre_mutex);

                                //cambiar_estado(pcb,READY, false);
                                //sem_post(&sem_procesos_ready);
                            }   

                          }

                        pthread_mutex_unlock(&mutexs_mutex_scheduler);

                        //liberar_cpu(socket_cpu);

                        send_executar_proceso_en_cpu(socket_cpu, pcb->pid);

                        free(nombre_mutex);

                        return 1;                         


                   }
                    
                    case MEM_ALLOC:{
                        //Recibimos los 3 params de mem alloc cpu
                        int pid;
                        uint32_t id_segmento;
                        int tamanio_segmento;

                        recv_mem_alloc_cpu(socket_cpu, &pid, &id_segmento, &tamanio_segmento);
                        log_info(logger,"## El proceso de pid (%d) solicita alocacion de memoria para el segmento con id (%d) y tamaño (%d)",pid,id_segmento,tamanio_segmento);
                        
                        log_info(logger,"## (%d) - Solicitó syscall: MEM_ALLOC", pid);
                        
                        //Le pedimos al km que le asigne espacio, recibiendo la direccion fisica base del segmento si tiene espacio
                        //en caso de no haber espacio, da un codigo de error negativo
                        pthread_mutex_lock(&mutex_km_req);
                        int direccion_fisica_nuevo_segmento = solicitar_memoria(socket_km_req, pid, id_segmento, tamanio_segmento);
                        pthread_mutex_unlock(&mutex_km_req);

                        
                        //Si encontro espacio, manda a ejecutar al cpu
                        if (direccion_fisica_nuevo_segmento >= 0){
                            log_info(logger,"## Se aloco un nuevo segmento de tamaño %d para el proceso de pid (%d)",tamanio_segmento,pid);
                            send_executar_proceso_en_cpu(socket_cpu, pcb->pid);
                            return 1; 

                        //Si no encontro espacio, pero el espacio total es suficiente solo que esta fragmentado necesita reordenar los procesos ejecutando
                        //Así puede reordenar la memoria física, itera todas las CPU en uso y desaloja a todas menos a la que atiende este MEM_ALLOC
                        //Espera a que la cpu que ejecuta este mem_alloc sea la unica
                        } else if(direccion_fisica_nuevo_segmento == SE_REQUIERE_DESALOJO_POR_COMPACTACION){
                            log_info(logger, "## Inicio compactacion");

                            if(!list_is_empty(cpus_usadas)) {
                                pthread_mutex_lock(&mutex_cpus);
                                for (int i = 0; i < list_size(cpus_usadas); i++) {
                                    t_cpu_usadas* info = list_get(cpus_usadas, i);
                                    if(info->socket != socket_cpu){
                                        send_desalojo_cpu(info->socket, info->pid);
                                    }
                                    
                                    }
                                    while (list_size(cpus_usadas) > 1) {
                                        pthread_mutex_unlock(&mutex_cpus);
                                        usleep(10000);
                                        pthread_mutex_lock(&mutex_cpus);
                                    }
                                    pthread_mutex_unlock(&mutex_cpus);
                                
                                }

                                //Una vez estan todas las cpu desalojadas, le avisamos al KM que compacte
                                //mientras el scheduler espera a que el km mueva todos los segmentos, actualice tablas
                                //y aplique el compaction_delay, ahi nos avisa que quedo todo reorganizado
                                //y podemos reintentar asignar
                                pthread_mutex_lock(&mutex_km_req);
                                send_compactacion_kernel_memory(socket_km_req);
                                recv_fin_compactacion_kernel_memory(socket_km_req);
                                pthread_mutex_unlock(&mutex_km_req);
                                            
                                //sleep(3);
                                //compactacion_realizada = 1;

                            //Reintentamos la memoria
                            log_info(logger, "## Fin compactacion");
                            pthread_mutex_lock(&mutex_km_req);
                            direccion_fisica_nuevo_segmento = solicitar_memoria(socket_km_req, pid, id_segmento, tamanio_segmento);
                            pthread_mutex_unlock(&mutex_km_req);

                            //Si pudo asignar, manda al cpu
                            if(direccion_fisica_nuevo_segmento >= 0){
                                log_info(logger, "## Segmento asignado tras compactacion. PID: %d, Base: %d", pid, direccion_fisica_nuevo_segmento);
                                send_executar_proceso_en_cpu(socket_cpu, pcb->pid);
                                return 1;
                            } else{ //Sino, falla y libera al cpu
                                log_error(logger, "## No se pudo asignar segmento tras compactacion. PID: %d", pid);
                                cambiar_estado_al_principio(pcb, READY, false);
                                sem_post(&sem_procesos_ready);
                                liberar_cpu(socket_cpu);
                                return 0;
                            }
                            

                        }else if(direccion_fisica_nuevo_segmento == FALLBACK_DIRECCION_SEGMENTO){
                            log_error(logger, "## Error leyendo el nuevo segmento. PID: %d", pid);
                        }

                        // Fallthrough: solo se llega aca si solicitar_memoria devolvio un error distinto
                        // de SE_REQUIERE_DESALOJO_POR_COMPACTACION (ej: OUT_OF_MEMORY).
                        // El enunciado indica que este escenario no se testea, queda sin manejo formal. (segun un comentario que leí)
                        send_executar_proceso_en_cpu(socket_cpu, pcb->pid);                        

                        return 1;
                    }

                    case MEM_FREE:{

                        int id_segmento;
                        int pid;

                        recv_mem_free_cpu(socket_cpu,&pid,&id_segmento);

                        log_info(logger,"## (%d) - Solicitó syscall: MEM_FREE", pid);

                        pthread_mutex_lock(&mutex_km_req);
                        send_liberar_espacio_en_memoria(socket_km_req, pid, id_segmento);
                        pthread_mutex_unlock(&mutex_km_req);

                        sem_post(&sem_revisar_desuspension);

                        send_executar_proceso_en_cpu(socket_cpu, pcb->pid);
                        return 1;
                    }

                    case INIT_PROC:{
                        int pid;
                        int nuevo_pid;
                        char* path;
                        int prioridad;
                        t_pcb* nuevo_pcb;

                        recv_new_process_cpu(socket_cpu, &pid , &path, &prioridad); 

                        log_info(logger,"## (%d) - Solicitó syscall: INIT_PROC", pid);

                        log_info(logger,"##Llego un proceso con una prioridad (%d)\n", prioridad);
                        
                        //Validamos si estamos usando cola multinivel, y si la prioridad esta en el rango permitido
                        if (obtener_algoritmo_planificacion() == ALGORITMO_CMN){
                            if(prioridad < 0 || prioridad >= obtener_num_queues()){
                                log_error(logger,
                                "## (%d) INIT_PROC rechazado: prioridad %d fuera de rango CMN [0, %d]",
                                pid,
                                prioridad,
                                obtener_num_queues() - 1
                            );
                            free(path);

                            send_executar_proceso_en_cpu(socket_cpu, pcb->pid); //Lo mando par que siga ejecutando el proceso padre, esto no deberia de bloquearlo
                            return 1;
                            }
                        }

                        pthread_mutex_lock(&pids);
                        contador_pid++;
                        nuevo_pid = contador_pid;
                        pthread_mutex_unlock(&pids);

                        nuevo_pcb = pcb_crear(nuevo_pid, path, prioridad);
                        free(path);
                    
                        pthread_mutex_lock(&mutex_colas);
                        list_add(cola_new,nuevo_pcb);
                        pthread_mutex_unlock(&mutex_colas);
                        sem_post(&sem_procesos_new);

                        //cambiar_estado(pcb,READY, true);
                        //sem_post(&sem_procesos_ready);

                        //liberar_cpu(socket_cpu);                  
                    
                        send_executar_proceso_en_cpu(socket_cpu, pcb->pid);

                        return 1;
                        
                    }

                default:{

                    log_info(logger,"Operacion no valida");

                    break;
                }

                }

    return 0;
}

void *hilo_asincrono_stdout(void *args){
    args_io_stdout* args_stdout = (args_io_stdout*) args;
    int pid = args_stdout->pid;
    t_log* logger = args_stdout->logger;
    int direccion = args_stdout->direccion;
    int tamanio = args_stdout->tamanio;
    free(args_stdout);

    pthread_mutex_lock(&mutex_km_req);
    char * datos_de_memoria = pedir_datos(socket_km_req,pid ,direccion, tamanio);
    pthread_mutex_unlock(&mutex_km_req);

    if(datos_de_memoria == NULL) {
        log_warning(logger, "## (%d) STDOUT cancelado: memoria no respondio", pid);
        return NULL;
    }

    pthread_mutex_lock(&mutex_io_stdout);

    send_stdout(socket_io_stdout,pid,datos_de_memoria);
    //send_stdout(socket_io_stdout,pid,"datos_de_memoria");

    pthread_mutex_unlock(&mutex_io_stdout);

    free(datos_de_memoria);

    return NULL;
}

//int compactacion;
     
t_pcb *iniciarPcb(t_pcb *pcb, t_log *logger){
    
    //compactacion = 0;

    while(!pcb->ya_esta_inicializado) {
            
            int resultado_segmento = PROC_CREADO_ERROR;
            pthread_mutex_lock(&mutex_km_req);
            send_init_proc(socket_km_req, pcb->pid, pcb->path_proceso); // TODO: KM
            recv_proceso_creado(socket_km_req, &resultado_segmento); // TODO: KM
            pthread_mutex_unlock(&mutex_km_req);
            /*
            if (compactacion == 0) {
                resultado_segmento = 0;
            }else{
                resultado_segmento = 1;
            }
            */
            if (resultado_segmento == PROC_CREADO_OK) {
                pcb->ya_esta_inicializado = true;
                log_warning(logger, "## (%d) Inicializado con éxito", pcb->pid);
            } else {
                ejecutar_compactacion(logger);
            }
        }

    return pcb;
}

void ejecutar_compactacion(t_log *logger){
    log_info(logger, "## Inicio compactacion");

    if(!list_is_empty(cpus_usadas)) {
        pthread_mutex_lock(&mutex_cpus);
        for (int i = 0; i < list_size(cpus_usadas); i++) {
            t_cpu_usadas* info = list_get(cpus_usadas, i);
            send_desalojo_cpu(info->socket, info->pid);
            }
            while (!list_is_empty(cpus_usadas)) {
                pthread_mutex_unlock(&mutex_cpus);
                usleep(10000);
                pthread_mutex_lock(&mutex_cpus);
            }
            pthread_mutex_unlock(&mutex_cpus);
        
        }

        pthread_mutex_lock(&mutex_km_req);
        send_compactacion_kernel_memory(socket_km_req);
        recv_fin_compactacion_kernel_memory(socket_km_req);
        pthread_mutex_unlock(&mutex_km_req);
                    
        //sleep(3);
        //compactacion = 1;

        log_info(logger, "## Fin compactacion");

}


void* thread_quantum(void* args) {
    t_args_quantum* qa = (t_args_quantum*) args;
    int pid = qa->pid;
    int cpu_fd = qa->cpu_fd;
    uint64_t dispatch_id = qa->dispatch_id;
    free(qa);

    usleep(obtener_rr_quantum() * 1000);


    bool sigue_en_exec = false;
    bool dispatch_sigue_activo = false;

    pthread_mutex_lock(&mutex_colas);
    sigue_en_exec = (find_by_pid(cola_exec, pid) != NULL);

    if (sigue_en_exec) {
        pthread_mutex_lock(&mutex_cpus);
        for (int i = 0; i < list_size(cpus_usadas); i++){
            t_cpu_usadas* info = list_get(cpus_usadas, i);

            if (info->socket == cpu_fd && info->pid == pid && info->dispatch_id == dispatch_id){
                dispatch_sigue_activo = true;
                break;
            }
        }
        if(dispatch_sigue_activo) {
            send_desalojo_quantum(cpu_fd, pid);
        }
        pthread_mutex_unlock(&mutex_cpus);
    }
    pthread_mutex_unlock(&mutex_colas);

    return NULL;
}

int tomar_cpu_para_pcb(t_pcb *pcb, uint64_t *dispatch_id){
    pthread_mutex_lock(&mutex_cpus);
    int socket_cpu = (intptr_t) list_remove(cpus_libres, 0);
    t_cpu_usadas* info = malloc(sizeof(t_cpu_usadas));
    info->socket = socket_cpu;
    info->pid = pcb->pid;
    info->dispatch_id = ++contador_dispatch_id; //aca le agregamos el id autoincremental

    list_add(cpus_usadas, info);

    if (dispatch_id != NULL) {
        *dispatch_id = info->dispatch_id;
    }
    pthread_mutex_unlock(&mutex_cpus);

    return socket_cpu;
}

void liberar_cpu(int socket){

    pthread_mutex_lock(&mutex_cpus);
    list_add(cpus_libres, (void*)(intptr_t)socket);
    buscar_cpu_usada(socket);
    pthread_mutex_unlock(&mutex_cpus);

    sem_post(&sem_cpus_libres);

}


void buscar_cpu_usada(int socket){
    for(int i = 0; i < list_size(cpus_usadas); i++){
        t_cpu_usadas* info = list_get(cpus_usadas, i);
        if(info->socket == socket) {
            list_remove(cpus_usadas, i);
            free(info);
            return;
        }
    }
}

t_pcb* cmn_obtener_siguiente(void){
    for(int i = 0; i < num_colas_cmn; i++){
        if(!list_is_empty(colas_cmn[i])){
            return list_remove(colas_cmn[i],0);
        }
    }
    return NULL;
}

// Busca entre las CPU en uso el proceso menos prioritario que pueda ser desalojado.
// IMPORTANTE: Se debe llamar con mutex_colas ya tomado
void cmn_verificar_preemption(t_pcb* pcb_nuevo, t_log* logger){ 
    if(!obtener_queue_preemption()) return;

    pthread_mutex_lock(&mutex_cpus);
    t_cpu_usadas* cpu_a_desalojar = NULL;
    t_pcb* pcb_a_desalojar = NULL;

    for(int i = 0; i < list_size(cpus_usadas); i++){
        t_cpu_usadas* cpu = list_get(cpus_usadas, i);
        t_pcb* pcb_ejecutando = find_by_pid(cola_exec, cpu->pid);

        if(pcb_ejecutando == NULL) continue;

        bool es_menos_prioritario_que_nuevo = pcb_nuevo->temp_prioridad < pcb_ejecutando->temp_prioridad;

        if(!es_menos_prioritario_que_nuevo) {
            continue;
        }

        if(cpu_a_desalojar == NULL && pcb_a_desalojar == NULL){ //Con chequear uno nos alcanza, pero con el fin de ser mas declarativo dejo ambos
            pcb_a_desalojar = pcb_ejecutando;
            cpu_a_desalojar = cpu;
        }
        else if(pcb_ejecutando->temp_prioridad > pcb_a_desalojar->temp_prioridad){
            pcb_a_desalojar = pcb_ejecutando;
            cpu_a_desalojar = cpu;
        }
    }

    if(cpu_a_desalojar != NULL && pcb_a_desalojar != NULL){ //Con validar uno alcanza, pero pongo ambos por declaratividad
        log_info(logger,
            "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso (%d) con prioridad %d",
            pcb_a_desalojar->pid,
            pcb_a_desalojar->temp_prioridad,
            pcb_nuevo->pid,
            pcb_nuevo->temp_prioridad
        );
    
        send_desalojo_prioridad(cpu_a_desalojar->socket, pcb_a_desalojar->pid);
    }

    pthread_mutex_unlock(&mutex_cpus);

}
