#include "../include/planificador_largo_plazo.h"


void *planificador_largo_plazo(void *args){

    args_planificador_largo_plazo *contexto = (args_planificador_largo_plazo*) args;

    while(1){

        log_info(contexto->logger, "Proceso esperando a entrar en la cola de new en largo plazo");

        /*El semaforo empieza en cero, cuando el sv escucha recibe un nuevo proceso, 
        crea el pcb y hace un post
        */
        sem_wait(&sem_procesos_new); //si el sem == 0, hace wait. Sino decrementa y ejecuta
      

        log_warning(contexto->logger,"Esperando al mutexx libre");
        pthread_mutex_lock(&mutex_colas); //Bloqueo para que ningun otro hilo puede modificarlo
        t_pcb* pcb= list_remove(cola_new,0);
        pthread_mutex_unlock(&mutex_colas); //Desbloqueo para que otro hilo lo pueda usar

        cambiar_estado(pcb,READY);
        
        log_info(contexto->logger, "(%d) Proceso entrando a la cola de ready desde largo plazo a corto plazo",pcb->pid);

        sem_post(&sem_procesos_ready);
        
    }

    
}