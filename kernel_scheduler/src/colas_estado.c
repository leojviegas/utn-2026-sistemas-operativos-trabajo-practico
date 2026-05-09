#include "../include/colas_estado.h"
#include <stdbool.h>

t_list* cola_new;
t_list* cola_ready;
t_list* cola_exec;
t_list* cola_exit;
t_list* cola_block;
t_list* cola_susp_block;
t_list* cola_susp_ready;



// un solo mutex para todas las colas: cada transicion toca dos colas a la vez
// (saca de una, mete en otra). con un mutex por cola se podria generar deadlock
// si dos threads intentan transiciones inversas al mismo tiempo.
pthread_mutex_t mutex_colas;

t_log* logger;

sem_t sem_procesos_new;
sem_t sem_procesos_ready;
sem_t sem_procesos_susp_ready;


void colas_inicializar() {
    cola_new        = list_create();
    cola_ready      = list_create();
    cola_exec       = list_create();
    cola_exit       = list_create();
    cola_block      = list_create();
    cola_susp_block = list_create();
    cola_susp_ready = list_create();

    pthread_mutex_init(&mutex_colas, NULL);


    sem_init(&sem_procesos_new, 0, 0);
    sem_init(&sem_procesos_ready, 0, 0);
    sem_init(&sem_procesos_susp_ready, 0, 0);
}

static t_list* lista_de_estado(estado_proceso estado) {
    switch (estado) {
        case NEW:        return cola_new;
        case READY:      return cola_ready;
        case EXEC:       return cola_exec;
        case EXIT:       return cola_exit;
        case BLOCK:      return cola_block;
        case SUSP_BLOCK: return cola_susp_block;
        case SUSP_READY: return cola_susp_ready;
        default:         return NULL;
    }
}

static int pid_buscado;
static bool mismo_pid(void* elemento) {
    return ((t_pcb*)elemento)->pid == pid_buscado;
}



void cambiar_estado(t_pcb* pcb, estado_proceso nuevo_estado) {
    pthread_mutex_lock(&mutex_colas);

    estado_proceso estado_anterior = pcb->estado;

    t_list* origen = lista_de_estado(estado_anterior);
    if (origen != NULL) {
        pid_buscado = pcb->pid;
        list_remove_by_condition(origen, mismo_pid);
    }

    pcb->estado = nuevo_estado;
    list_add(lista_de_estado(nuevo_estado), pcb);

    pthread_mutex_unlock(&mutex_colas);

    // log obligatorio de la consigna
    log_info(logger, "## (%d) Pasa del estado %s al estado %s",
             pcb->pid,
             estado_a_string(estado_anterior),
             estado_a_string(nuevo_estado));
}

void colas_destruir() {
    list_destroy(cola_new);
    list_destroy(cola_ready);
    list_destroy(cola_exec);
    list_destroy(cola_exit);
    list_destroy(cola_block);
    list_destroy(cola_susp_block);
    list_destroy(cola_susp_ready);

    pthread_mutex_destroy(&mutex_colas);
}



t_pcb *find_by_pid(t_list *list, int pid){
    bool contain_pid(void *ptr){
        t_pcb *pcb = (t_pcb *) ptr;

        return pcb->pid == pid; 
    }

    return list_remove_by_condition(list, contain_pid);
}

