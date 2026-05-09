#include "../include/pcb.h"
#include "../include/colas_estado.h"

t_pcb* pcb_crear(int pid, char* path, int prioridad) {
    t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->pid = pid;
    pcb->estado = NEW;
    pcb->prioridad = prioridad;
    pcb->fd_cpu = -1;
    pcb->path_proceso = strdup(path);
    pcb->tiempo_en_block = 0;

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
