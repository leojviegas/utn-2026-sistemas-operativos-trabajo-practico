#include "../include/planficador_medio_plazo.h"

void *planificador_medio_plazo(void *args){

    args_planificador_medio_plazo *contexto = (args_planificador_medio_plazo*) args;


    while (1)
    {
        sem_wait(&sem_revisar_desuspension);

        if(kernel_apagado) break;

        pthread_mutex_lock(&mutex_colas);

        if(list_is_empty(cola_susp_ready)) {
            pthread_mutex_unlock(&mutex_colas);
            continue;
        }
    
        list_sort(cola_susp_ready, comparador_prioridad_y_tiempo);
        t_list* candidatos = list_duplicate(cola_susp_ready);
        
        pthread_mutex_unlock(&mutex_colas);

        t_list_iterator* cola_susp_ready_it = list_iterator_create(candidatos);
        while(list_iterator_has_next(cola_susp_ready_it)) {
            t_pcb* pcb_candidato = list_iterator_next(cola_susp_ready_it);
            
            log_info(contexto->logger, "## [PMP] Intentando des-suspender PID: %d", pcb_candidato->pid);

            pthread_mutex_lock(&mutex_km_req);
            send_desuspender_proceso(socket_km_req, pcb_candidato->pid);
            
            int resultado = 0;
            
            recv_resultado_desuspension(socket_km_req, &resultado); 
            pthread_mutex_unlock(&mutex_km_req);

            if(resultado == DESUSPENSION_OK) { // Usamos enum para ver que efectivamente entro
                pthread_mutex_lock(&mutex_colas);
                
                
                t_pcb* pcb = find_by_pid(cola_susp_ready, pcb_candidato->pid);
                if (pcb != NULL) {
                    sin_mutex_cambiar_estado(pcb_candidato, READY,true);
                    pcb->ya_esta_inicializado = true;

                    log_info(contexto->logger, "## [PMP] PID: %d ya está en READY", pcb_candidato->pid);


                    sem_post(&sem_procesos_ready); 
                }else{
                    log_info(contexto->logger, "## [PMP] PID: %d seguirá en disco (Memoria llena)", pcb_candidato->pid);
                }
                
                pthread_mutex_unlock(&mutex_colas);
            } 
        }
        
        list_iterator_destroy(cola_susp_ready_it);
        list_destroy(candidatos); // Destruimos la lista temporal
    }

    log_warning(contexto->logger, "Planificador de medio plazo finalizado");
    return NULL;
}


bool comparador_prioridad_y_tiempo(void* a, void* b){
    t_pcb* pcb1 = (t_pcb*) a;
    t_pcb* pcb2 = (t_pcb*) b;

    if(pcb1->temp_prioridad != pcb2->temp_prioridad){
        return pcb1->temp_prioridad < pcb2->temp_prioridad; 
    }else{
        return pcb1->tiempo_en_suspension < pcb2->tiempo_en_suspension;
    }
}


void *contador_de_tiempo_en_block(void* args){
    t_args_block* args_block = (t_args_block*) args;
    int pid = args_block->pid;
    uint64_t block_id = args_block->block_id;

    free(args_block);

    usleep(obtener_suspension_timeout()*1000);

    pthread_mutex_lock(&mutex_colas); 
    t_pcb *pcb = find_by_pid(cola_block,pid);   
    if(pcb != NULL){
        // Doble validacion:
        // 1. block_id: el timer sabe si este bloqueo fue el que lo lanzo
        // 2. elapsed_ms: confirmacion por tiempo — si el proceso reentro a BLOCK recientemente, el timer es viejo
        struct timespec ahora;
        clock_gettime(CLOCK_MONOTONIC, &ahora);
        const long MS_POR_SEGUNDO   = 1000L;
        const long NS_POR_MS        = 1000000L;
        long elapsed_ms = (ahora.tv_sec  - pcb->inicio_bloqueo.tv_sec)  * MS_POR_SEGUNDO
                        + (ahora.tv_nsec - pcb->inicio_bloqueo.tv_nsec) / NS_POR_MS;

        if(pcb->block_id == block_id && elapsed_ms >= obtener_suspension_timeout()){
            sin_mutex_cambiar_estado(pcb,SUSP_BLOCK, false);
            pcb->ya_esta_inicializado = false;
            pthread_mutex_lock(&mutex_km_req);
            send_suspender_proceso(socket_km_req,pcb->pid);
            pthread_mutex_unlock(&mutex_km_req);
        } else {
            log_warning(logger, "## [PMP] Timer de suspension descartado para PID: %d (block_id esperado: %lu, actual: %lu, elapsed: %ldms)",
                        pid, block_id, pcb->block_id, elapsed_ms);
        }
    }
    pthread_mutex_unlock(&mutex_colas);  

    return NULL;
    
}