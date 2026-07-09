#include "../include/pcb.h"
#include "../include/colas_estado.h"

//Implementacion del setter de temp_prioridad
static void pcb_set_temp_prioridad_impl(t_pcb* self, int temp_prioridad, t_log* logger){
    if(self == NULL) return;

    int prioridad_anterior = self->temp_prioridad;

    if(prioridad_anterior == temp_prioridad) return;

    self->temp_prioridad = temp_prioridad;

    log_info(logger,
        "## %d Cambio de prioridad: %d - %d",
        self->pid,
        prioridad_anterior,
        temp_prioridad
    );
}

t_pcb* pcb_crear(int pid, char* path, int prioridad) {
    t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid;
    pcb->estado = NEW;
    pcb->prioridad = prioridad; //prioridad base/inicial
    pcb->temp_prioridad = prioridad; //prioridad actual
    pcb->fd_cpu = -1;
    pcb->path_proceso = strdup(path);
    pcb->tiempo_en_suspension = 0;
    pcb->direccion_fisica = 0;
    pcb->ya_esta_inicializado = false;
    pcb->tamanio_io = 0;
    pcb->block_id = 0;
    pcb->inicio_bloqueo.tv_sec = 0;
    pcb->inicio_bloqueo.tv_nsec = 0;

    //Asignacion de metodos
    pcb->set_temp_prioridad = pcb_set_temp_prioridad_impl;

    //list_add(cola_new,pcb);

    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb->pid);

    return pcb;
}

void pcb_destruir(t_pcb* pcb) {
    if (pcb == NULL) return;
    free(pcb->path_proceso);
    free(pcb);
}

// convierte el enum a string para los logs obligatorios de la consigna
// ej: "## (3) Pasa del estado READY al estado EXEC"
char* estado_a_string(estado_proceso estado) {
    switch (estado) {
        case NEW:        return "NEW";
        case READY:      return "READY";
        case EXEC:       return "EXEC";
        case EXIT:       return "EXIT";
        case BLOCK:      return "BLOCK";
        case SUSP_BLOCK: return "SUSP_BLOCK";
        case SUSP_READY: return "SUSP_READY";
        default:         return "DESCONOCIDO";
    }
}
