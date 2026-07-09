#include "../include/colas_estado.h"
#include "../include/planificador_corto_plazo.h"
#include <stdbool.h>
#include <commons/string.h>

t_list* cola_new;
t_list* cola_ready;
t_list* cola_exec;
t_list* cola_exit;
t_list* cola_block;
t_list* cola_susp_block;
t_list* colas_de_estado;
t_list* cola_susp_ready;

t_list** colas_cmn = NULL;
int num_colas_cmn = 0;



// un solo mutex para todas las colas: cada transicion toca dos colas a la vez
// (saca de una, mete en otra). con un mutex por cola se podria generar deadlock
// si dos threads intentan transiciones inversas al mismo tiempo.
pthread_mutex_t mutex_colas;

t_log* logger;

sem_t sem_procesos_new;
sem_t sem_procesos_ready;
sem_t sem_revisar_desuspension;

pthread_mutex_t pids;

int contador_pid;

void colas_inicializar() {
    cola_new        = list_create();
    cola_ready      = list_create();
    cola_exec       = list_create();
    cola_exit       = list_create();
    cola_block      = list_create();
    cola_susp_block = list_create();
    cola_susp_ready = list_create();

    colas_de_estado = list_create();

    list_add(colas_de_estado, cola_new);
    list_add(colas_de_estado, cola_ready);
    list_add(colas_de_estado, cola_exec);
    list_add(colas_de_estado, cola_exit);
    list_add(colas_de_estado, cola_block);
    list_add(colas_de_estado, cola_susp_block);
    list_add(colas_de_estado, cola_susp_ready);

    pthread_mutex_init(&mutex_colas, NULL);
    pthread_mutex_init(&pids, NULL);


    sem_init(&sem_procesos_new, 0, 0);
    sem_init(&sem_procesos_ready, 0, 0);
    sem_init(&sem_revisar_desuspension, 0, 0);


    contador_pid = 0;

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

void loggear_colas_ready() {
    char* pids = string_new();
    string_append(&pids, "[");
    
    for(int i = 0; i < list_size(cola_ready); i++) {
        t_pcb* p = list_get(cola_ready, i);
        string_append_with_format(&pids, "%d", p->pid);
        if (i < list_size(cola_ready) - 1) string_append(&pids, ", ");
    }
    
    string_append(&pids, "]");
    log_info(logger, "Cola Ready: %s", pids);
    free(pids);

    if (obtener_algoritmo_planificacion() == ALGORITMO_CMN && colas_cmn != NULL) {
        for (int i = 0; i < num_colas_cmn; i++) {
            char* pids_cmn = string_new();
            string_append(&pids_cmn, "[");
            for (int j = 0; j < list_size(colas_cmn[i]); j++) {
                t_pcb* p = list_get(colas_cmn[i], j);
                string_append_with_format(&pids_cmn, "%d", p->pid);
                if (j < list_size(colas_cmn[i]) - 1) string_append(&pids_cmn, ", ");
            }
            string_append(&pids_cmn, "]");
            log_info(logger, "Cola Ready CMN %d: %s", i, pids_cmn);
            free(pids_cmn);
        }
    }
}

void sin_mutex_cambiar_estado(t_pcb* pcb, estado_proceso nuevo_estado, bool verificar_preemption) {
 
    if (pcb->estado == EXIT && nuevo_estado == EXIT) {
        return;
    }

    estado_proceso estado_anterior = pcb->estado;

    t_list* origen = lista_de_estado(estado_anterior);
    if (origen != NULL) {
        pid_buscado = pcb->pid;
        list_remove_by_condition(origen, mismo_pid);
    }

    pcb->estado = nuevo_estado;
    list_add(lista_de_estado(nuevo_estado), pcb);

    if (nuevo_estado == BLOCK) {
        clock_gettime(CLOCK_MONOTONIC, &pcb->inicio_bloqueo);
    }

    if (obtener_algoritmo_planificacion() == ALGORITMO_CMN && colas_cmn != NULL){
        if (estado_anterior == READY && pcb->temp_prioridad < num_colas_cmn) list_remove_element(colas_cmn[pcb->temp_prioridad], pcb);
        if (nuevo_estado == READY && pcb->temp_prioridad < num_colas_cmn){
            list_add(colas_cmn[pcb->temp_prioridad], pcb);

            if(verificar_preemption){
                cmn_verificar_preemption(pcb, logger);
            }
        } 
    }

    // log obligatorio de la consigna
    log_info(logger, "## (%d) Pasa del estado %s al estado %s",
             pcb->pid,
             estado_a_string(estado_anterior),
             estado_a_string(nuevo_estado));
    
    if (nuevo_estado == READY) {
        loggear_colas_ready();
    }
}


void cambiar_estado(t_pcb* pcb, estado_proceso nuevo_estado, bool verificar_preemption){
    pthread_mutex_lock(&mutex_colas);
    sin_mutex_cambiar_estado(pcb,nuevo_estado, verificar_preemption);
    pthread_mutex_unlock(&mutex_colas);
}
//Cuando hacemos cambios de estado por desalojo, deben moverse al principio (lo pide el enunciado) ! por lo que necesitamos esa funcionalidad
void cambiar_estado_al_principio(t_pcb* pcb, estado_proceso nuevo_estado, bool verificar_preemption){
    pthread_mutex_lock(&mutex_colas);

    estado_proceso estado_anterior = pcb->estado;

    t_list* origen = lista_de_estado(estado_anterior);
    if(origen != NULL){
        pid_buscado = pcb->pid;
        list_remove_by_condition(origen, mismo_pid);
    }

    pcb->estado = nuevo_estado;
    t_list* destino = lista_de_estado(nuevo_estado);
    list_add_in_index(destino,0,pcb);

    if(obtener_algoritmo_planificacion() == ALGORITMO_CMN){
        if(colas_cmn != NULL && pcb->temp_prioridad < num_colas_cmn && nuevo_estado == READY){
            list_add_in_index(colas_cmn[pcb->temp_prioridad], 0, pcb);
            if(verificar_preemption){
                cmn_verificar_preemption(pcb, logger);
            }
        }
    }

    log_info(logger, "## (%d) Pasa del estado %s al estado %s",
        pcb->pid,
        estado_a_string(estado_anterior),
        estado_a_string(nuevo_estado)
    );

    if (nuevo_estado == READY) {
        loggear_colas_ready();
    }

    pthread_mutex_unlock(&mutex_colas);
}


void colas_destruir() {
    list_destroy_and_destroy_elements(cola_new, (void*)pcb_destruir);
    list_destroy_and_destroy_elements(cola_ready, (void*)pcb_destruir);
    list_destroy_and_destroy_elements(cola_exec, (void*)pcb_destruir);
    list_destroy_and_destroy_elements(cola_exit, (void*)pcb_destruir);
    list_destroy_and_destroy_elements(cola_block, (void*)pcb_destruir);
    list_destroy_and_destroy_elements(cola_susp_block, (void*)pcb_destruir);
    list_destroy_and_destroy_elements(cola_susp_ready, (void*)pcb_destruir);

    list_destroy(colas_de_estado);

    if (colas_cmn != NULL) {
        colas_cmn_destruir();
    }

    pthread_mutex_destroy(&mutex_colas);
    pthread_mutex_destroy(&pids);
}



t_pcb *find_by_pid(t_list *list, int pid){
    bool contain_pid(void *ptr){
        t_pcb *pcb = (t_pcb *) ptr;

        return pcb->pid == pid; 
    }

    return list_find(list, contain_pid);
}

//Buscamos de entre todas las colas, si alguna tiene el pid que queremos
t_pcb* find_by_pid_en_colas(int pid){
    for(int i = 0; i < list_size(colas_de_estado); i++){
        t_list* cola = list_get(colas_de_estado, i);
        t_pcb* pcb = find_by_pid(cola, pid);

        if(pcb != NULL) return pcb;
    }
    return NULL;
}

void colas_cmn_inicializar(int n){
    num_colas_cmn = n;
    colas_cmn = malloc(n * sizeof(t_list*));
    for(int i = 0; i<n; i++) colas_cmn[i] = list_create();
}

void colas_cmn_destruir(){
    for(int i = 0; i<num_colas_cmn; i++) list_destroy(colas_cmn[i]);
    free(colas_cmn);
    colas_cmn = NULL;
}

//Lo removemos de la cola en la que estaba y lo agregamos en la nueva que pertenece!
//PRECONDICION: llamar siempre con mutex_colas tomado
void reubicar_pcb_ready_por_prioridad(t_pcb* pcb, int prioridad_anterior, bool verificar_preemption){
    if(pcb == NULL) return;
    if(obtener_algoritmo_planificacion() != ALGORITMO_CMN || colas_cmn == NULL) return;
    if(pcb->estado != READY) return;
    if(prioridad_anterior == pcb->temp_prioridad) return;

    if(prioridad_anterior >= 0 && prioridad_anterior < num_colas_cmn){ //validacion casi innecesaria, siempre deberia de estar en este rango, pero mejor cuidarlo por las dudas
        list_remove_element(colas_cmn[prioridad_anterior], pcb);
    }

    if(pcb->temp_prioridad >= 0 && pcb->temp_prioridad < num_colas_cmn){
        list_add(colas_cmn[pcb->temp_prioridad], pcb);

        if(verificar_preemption){
            cmn_verificar_preemption(pcb, logger);
        }
    }

    loggear_colas_ready();
}