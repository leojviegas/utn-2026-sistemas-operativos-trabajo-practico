#include "../include/planificador_corto_plazo.h"

   void *planificador_corto_plazo(void *args){

       args_planificador_corto_plazo *contexto = (args_planificador_corto_plazo*) args;

       switch (obtener_algoritmo_planificacion()) {

       case ALGORITMO_FIFO:
           while (1) {
           sem_wait(&sem_procesos_ready);

           pthread_mutex_lock(&mutex_colas);
           t_pcb* pcb = list_remove(cola_ready, 0);
           pthread_mutex_unlock(&mutex_colas);

           log_info(contexto->logger,"(%d) Llego el proceso a la cola de listos",pcb->pid);

           log_info(contexto->logger, "Esperando un cpu libre");
           sem_wait(&sem_cpus_libres); // Esperamos a que haya una cpu libre

           int socket_cpu = (intptr_t) list_remove(cpus_libres, 0);
           t_cpu_usadas* info = malloc(sizeof(t_cpu_usadas));
           info->socket = socket_cpu;
           info->pid = pcb->pid;
           list_add(cpus_usadas, info);

           preparar_proceso(pcb, contexto->logger, socket_cpu);

           cambiar_estado(pcb, EXEC);

           // send_executar_proceso_en_cpu(socket_cpu, pcb->pid); // TODO: Que lo implemente CPU

           log_info(contexto->logger,"Proceso enviado a ejecutar en la cpu");

           op_code codp;

           //recv(socket_cpu, &codp, sizeof(op_code), 0);

           codp = SLEEP;

           resolver_syscall(codp, pcb, socket_cpu, contexto->logger);



       }
       break;

       case ALGORITMO_RR:
           while (1) {
               sem_wait(&sem_procesos_ready);

               pthread_mutex_lock(&mutex_colas);
               t_pcb* pcb = list_remove(cola_ready, 0);
               pthread_mutex_unlock(&mutex_colas);

               log_info(contexto->logger, "(%d) [RR] Llego el proceso a la cola de listos", pcb->pid);



               sem_wait(&sem_cpus_libres);
               int socket_cpu = (intptr_t) list_remove(cpus_libres, 0);
               t_cpu_usadas* info = malloc(sizeof(t_cpu_usadas));
               info->socket = socket_cpu;
               info->pid = pcb->pid;
               list_add(cpus_usadas, info);

               preparar_proceso(pcb, contexto->logger, socket_cpu);

               cambiar_estado(pcb, EXEC);

               //send_executar_proceso_en_cpu(socket_cpu, pcb->pid) // TODO: CPU

               t_args_quantum* qa = malloc(sizeof(t_args_quantum));
               qa->pid    = pcb->pid;
               qa->cpu_fd = socket_cpu;
               pthread_t tid_quantum;
               pthread_create(&tid_quantum, NULL, thread_quantum, qa);
               pthread_detach(tid_quantum);

               op_code codp;
               recv(socket_cpu, &codp, sizeof(op_code), 0);

               if (codp == INTERRUPCION) {
                   log_info(logger, "## (%d) - Desalojado por fin de quantum", pcb->pid);
                   cambiar_estado(pcb, READY);
                   sem_post(&sem_procesos_ready);
                   list_add(cpus_libres, (void*)(intptr_t)socket_cpu);
                   sem_post(&sem_cpus_libres);
               } else {
                   resolver_syscall(codp, pcb, socket_cpu, contexto->logger);
               }
           }
           break;

       case ALGORITMO_CMN:
           break;

       default:
           log_error(contexto->logger, "Algoritmo de planificacion no reconocido");
           break;
       }

       return NULL;
   }


   t_pcb* preparar_proceso(t_pcb *pcb, t_log *logger, int socket){

       while(!pcb->ya_esta_inicializado){
           log_info(logger, "(%d) Solicitando inicialización en Memoria", pcb->pid);
           //send_init_proc(socket_kernel_memory, pcb->pid, pcb->path_proceso);
           int resultado = RESULTADO_EXITOSO; // Simulado
           //recv_proceso_creado(socket_kernel_memory, &resultado);

           if (resultado == RESULTADO_EXITOSO) {
               pcb->ya_esta_inicializado = true;
           }else{
           ejecutar_compactacion(logger, socket);
           // El bucle while hará que reintente send_init_proc después de compactar
           }
       }
       return pcb;

   }


   void ejecutar_compactacion(t_log *logger,int socket){
       log_info(logger, "## Inicio compactacion");

       if (!list_is_empty(cpus_usadas)) {
           pthread_mutex_lock(&mutex_cpus);
           for (int i = 0; i < list_size(cpus_usadas); i++) {
               t_cpu_usadas* info = list_get(cpus_usadas, i);

               if (info->socket != socket) {
                   // send_desalojo_cpu(info->socket, DESALOJO_COMPACTACION);
               }

           }

       while (!list_is_empty(cpus_usadas)) {
           pthread_mutex_unlock(&mutex_cpus);
           usleep(10000);
           pthread_mutex_lock(&mutex_cpus);
       }
       pthread_mutex_unlock(&mutex_cpus);
       }

       // send_compactar(socket_kernel_memory);
       // recv_compactacion_finalizada(socket_kernel_memory);

       log_info(logger, "## Fin compactacion");
   }



   void resolver_syscall(op_code codp, t_pcb *pcb, int socket_cpu, t_log *logger){

    switch (codp)
                   {
                       case SLEEP:{
                           int tiempo_durmiendo;
                           int pid;

                           //recv_sleep_cpu(socket_cpu,&pid , &tiempo_durmiendo); //TODO : Que lo implemente CPU

                           cambiar_estado(pcb,BLOCK);


                           //Controlo el tiempo que el proceso se encuentra bloqueado, dado por archivo
                           //Si lo supero se suspende el proceso
                           pthread_t tid_proceso;
                           pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
                           pthread_detach(tid_proceso);


                           pthread_mutex_lock(&mutex_io_sleep);

                           //send_sleep(socket_io_sleep,pcb->pid,tiempo_durmiendo); // le mando a la io lo qque tiene que hacer
                           send_sleep(socket_io_sleep,pcb->pid,500);

                           pthread_mutex_unlock(&mutex_io_sleep);

                           liberar_cpu(socket_cpu);



                           //El recv de fin_io esta en el serverEscucha.c

                           break;
                       }

                       case STDIN:{
                           int pid;
                           int tamanio_a_leer;
                           int direccion_logica;

                           recv_stdin_o_stdout_cpu(socket_cpu,&pid,&tamanio_a_leer, &direccion_logica); //TODO : recibo de la cpu los registros actualizados y el tamaño a leer en memoria y la direccion logica donde debo guardar ese dato

                           pcb->direccion_logica = direccion_logica;

                           cambiar_estado(pcb,BLOCK);

                           pthread_t tid_proceso;
                           pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
                           pthread_detach(tid_proceso);


                           pthread_mutex_lock(&mutex_io_stdin);

                           send_stdin(socket_io_stdin,pcb->pid,tamanio_a_leer);
                           //send_stdin(socket_io_stdin,pcb->pid,sizeof(char)*4);
                           pthread_mutex_unlock(&mutex_io_stdin);

                           liberar_cpu(socket_cpu);

                           //EL recv del mensaje de la io esta en el serverEscucha.c
                           //El recv de fin_io esta en el serverEscucha.c

                           break;

                       }

                       case STDOUT:{
                           int pid;
                           int tamanio_a_leer;
                           int direccion_logica;

                           recv_stdin_o_stdout_cpu(socket_cpu,&pid, &tamanio_a_leer, &direccion_logica); //TODO : recibo de la cpu los registros a actualizar, el tamanio a leer y la direccion logica donde esta el dato a buscar en memoria

                           pcb->direccion_logica = direccion_logica;

                           cambiar_estado(pcb,BLOCK);

                           pthread_t tid_proceso;

                           pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
                           pthread_detach(tid_proceso);

                           args_io_stdout* args_stdout = malloc(sizeof(args_io_stdout));
                           args_stdout->pcb = pcb;
                           args_stdout->direccion = direccion_logica;
                           args_stdout->tamanio = tamanio_a_leer;

                           pthread_t tid_stdout;
                           pthread_create(&tid_stdout, NULL, hilo_asincrono_stdout, args_stdout);
                           pthread_detach(tid_stdout);

                           liberar_cpu(socket_cpu);

                           break;

                           //El recv de fin_io esta en el serverEscucha.c
                       }

                       case EXIT_PROC:{

                           int pid;

                           //recv_exit_cpu(socket_cpu, &pid); TODO Por lado del cpu

                           cambiar_estado(pcb,EXIT);

                           //send_liberar_estructuras(socket_kernel_memory, pcb->pid); TODO Por lado de memoria

                           //recv_liberar_estructuras_km(socket_kernel_memory, pcb->pid);

                           liberar_cpu(socket_cpu);

                           break;
                       }

                       case MUTEX_CREATE:{

                           int pid;
                           char*nombre_mutex;
                           //char*nombre_mutex = strdup("mutex-1");
                           t_mutex_scheduler* mutex;

                           //recv_mutex_create_cpu(socket_cpu, &pid, &nombre_mutex); TODO, por lado de cpu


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

                           cambiar_estado(pcb,READY);
                           sem_post(&sem_procesos_ready);

                           liberar_cpu(socket_cpu);

                           break;
                       }

                       case MUTEX_LOCK:{

                           int pid;
                           char*nombre_mutex;
                           t_mutex_scheduler* mutex;

                           //recv_mutex_lock_cpu(socket_cpu, &pid, &nombre_mutex); TODO, por lado del cpu


                           pthread_mutex_lock(&mutexs_mutex_scheduler);
                           mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);

                           if(mutex == NULL){
                               log_info(logger,"##El mutex con nombre %s no se encuentra creado",nombre_mutex);
                               pthread_mutex_unlock(&mutexs_mutex_scheduler);

                           }else{

                               if(mutex->pid_duenio_del_mutex == -1){
                                   mutex->pid_duenio_del_mutex = pcb->pid;
                                   log_info(logger," ## (%d) Toma el Mutex %s",pcb->pid,mutex->nombre_mutex);
                                   pthread_mutex_unlock(&mutexs_mutex_scheduler);

                                   cambiar_estado(pcb,READY);
                                   sem_post(&sem_procesos_ready);

                               }else{

                                   log_info(logger,"## El mutex se encuentra tomado por el proceso de pid (%d)",mutex->pid_duenio_del_mutex);

                                   list_add(mutex->cola_de_procesos_bloqueados,pcb);
                                   pthread_mutex_unlock(&mutexs_mutex_scheduler);

                                   cambiar_estado(pcb, BLOCK);


                                   pthread_t tid_proceso;

                                   pthread_create(&tid_proceso, NULL, contador_de_tiempo_en_block, (void*)(intptr_t)pcb->pid);
                                   pthread_detach(tid_proceso);
                               }


                           }

                           liberar_cpu(socket_cpu);

                           free(nombre_mutex);

                           break;

                       }

                       case MUTEX_UNLOCK:{

                           int pid;
                           char*nombre_mutex;
                           t_mutex_scheduler* mutex;

                           //recv_mutex_unlock_cpu(socket_cpu, &pid, &nombre_mutex); TODO


                           pthread_mutex_lock(&mutexs_mutex_scheduler);
                           mutex = buscar_mutex(mutexs_scheduler, nombre_mutex);

                             if(mutex == NULL){
                               log_info(logger,"##El mutex con nombre %s no se encuentra creado",nombre_mutex);
                               pthread_mutex_unlock(&mutexs_mutex_scheduler);

                             }else{

                               if(mutex->pid_duenio_del_mutex == pcb->pid){

                                   if(!list_is_empty (mutex->cola_de_procesos_bloqueados)){

                                       t_pcb *pcb_a_despertar = list_remove(mutex->cola_de_procesos_bloqueados,0);
                                       mutex->pid_duenio_del_mutex = pcb_a_despertar->pid;


                                       if(pcb_a_despertar->estado == BLOCK){
                                           cambiar_estado(pcb_a_despertar,READY);
                                       }else{
                                           cambiar_estado(pcb_a_despertar,SUSP_READY);
                                       }
                                       sem_post(&sem_procesos_ready);

                                   }else{
                                       mutex->pid_duenio_del_mutex = -1;
                                   }

                                   log_info(logger," ## (%d) Libera el Mutex %s",pcb->pid,mutex->nombre_mutex);


                                   cambiar_estado(pcb,READY);
                                   sem_post(&sem_procesos_ready);
                               }

                             }

                           pthread_mutex_unlock(&mutexs_mutex_scheduler);

                           liberar_cpu(socket_cpu);

                           free(nombre_mutex);

                           break;


                      }

                       case MEM_ALLOC:{

                           int tamanio_registro;
                           int pid;


                           // recv_mem_alloc_cpu(socket_cpu, &pid, &tamanio_registro);

                           int direccion_logica_nuevo_registro = -1;
                           bool asignacion_exitosa = false;

                           while (!asignacion_exitosa) {
                               // direccion_logica_nuevo_registro = solicitar_memoria(socket_kernel_memory, pid, tamanio_registro);

                               // Simulación de valores de retorno para el ejemplo
                               int resultado_memoria = 1; // 1 = Exito, -1 = Hay que compactar
                               if(resultado_memoria == RESULTADO_EXITOSO) {
                                   asignacion_exitosa = true;
                               }else{
                               log_info(logger, "## Memoria fragmentada - Inicio compactación por MEM_ALLOC");
                               ejecutar_compactacion(logger, socket_cpu);
                               }
                           }

                           // send_mem_alloqueada_cpu(socket_cpu, pid, direccion_logica_nuevo_registro);

                           cambiar_estado(pcb,READY);
                           sem_post(&sem_procesos_ready);

                           liberar_cpu(socket_cpu);

                           break;
                       }

                       case MEM_FREE:{

                           int direccion_logica_a_liberar;
                           int pid;

                           recv_mem_free_cpu(socket_cpu,&pid,&direccion_logica_a_liberar);

                           send_liberar_espacio_en_memoria(socket_kernel_memory, pid, direccion_logica_a_liberar);

                           //send_mem_free_realizado(socket_cpu); //TODO HABLAR CON MATHI

                           cambiar_estado(pcb,READY);
                           sem_post(&sem_procesos_ready);

                           liberar_cpu(socket_cpu);

                           break;
                       }

                       case INIT_PROC:{
                           int nuevo_pid;
                           char* path = strdup("hola.txt");
                           int prioridad;
                           t_pcb* nuevo_pcb;

                           //recv_new_process_cpu(socket_cpu, path, prioridad); TODO
                           log_info(logger,"##Llego un proceso con una prioridad (%d)\n", prioridad);


                           pthread_mutex_lock(&pids);
                           contador_pid++;
                           nuevo_pid = contador_pid;
                           pthread_mutex_unlock(&pids);

                           nuevo_pcb = pcb_crear(nuevo_pid, path, prioridad);

                           pthread_mutex_lock(&mutex_colas);
                           list_add(cola_new,nuevo_pcb);
                           pthread_mutex_unlock(&mutex_colas);
                           sem_post(&sem_procesos_new);

                           cambiar_estado(pcb,READY);
                           sem_post(&sem_procesos_ready);

                           liberar_cpu(socket_cpu);

                           break;

                       }

                   default:{

                       log_info(logger,"Operacion no valida");

                       break;
                   }

                   }




               }



   void* thread_quantum(void* args) {
       t_args_quantum* qa = (t_args_quantum*) args;
       int pid    = qa->pid;
       int cpu_fd = qa->cpu_fd;
       free(qa);

       usleep(obtener_rr_quantum() * 1000);

       pthread_mutex_lock(&mutex_colas);
       bool sigue_en_exec = (find_by_pid(cola_exec, pid) != NULL);
       pthread_mutex_unlock(&mutex_colas);

       if (sigue_en_exec) {
           log_info(logger, "## (%d) - Desalojado por fin de quantum", pid);
           op_code interrupcion = INTERRUPCION;
           send(cpu_fd, &interrupcion, sizeof(op_code), 0);
       }

       return NULL;
   }

   void *contador_de_tiempo_en_block(void* args){

       int pid = (intptr_t) args;

       usleep(obtener_suspension_timeout()*1000);

       pthread_mutex_lock(&mutex_colas);
       t_pcb *pcb = find_by_pid(cola_block,pid);
       if(pcb != NULL){
           sin_mutex_cambiar_estado(pcb,SUSP_BLOCK);

           //send_suspender_proceso(socket_kernel_memory,pcb->pid);

           //sem_post(&sem_procesos_susp_block);
       }
       pthread_mutex_unlock(&mutex_colas);

       return NULL;

   }

   void *hilo_asincrono_stdout(void *args){
       args_io_stdout* a = (args_io_stdout*) args;

       // 1. Pedir datos a Memoria (Acá el hilo se bloquea, pero el Planificador NO)
       char* datos = pedir_datos(socket_kernel_memory, a->pcb->pid, a->direccion, a->tamanio);

        // 2. Enviar a la I/O
       pthread_mutex_lock(&mutex_io_stdout);
       send_stdout(socket_io_stdout, a->pcb->pid, datos);
       pthread_mutex_unlock(&mutex_io_stdout);

       free(datos);
       free(a);
       return NULL;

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
