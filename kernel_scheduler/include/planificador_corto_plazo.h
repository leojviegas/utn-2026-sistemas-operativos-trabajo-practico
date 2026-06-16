#ifndef PLANIFICADOR_CORTO_PLAZO
#define PLANIFICADOR_CORTO_PLAZO

#include <commons/log.h>
#include "config_kernel.h"
#include "colas_estado.h"
#include "iniciar_modulos.h"
#include "planficador_medio_plazo.h"
#include "mutexs.h"
#include <utils/protocolos.h>

#include <stdint.h>
#include <unistd.h>



typedef struct 
{
    t_log* logger;

}args_planificador_corto_plazo;

typedef struct {
    int pid;
    int direccion;
    int tamanio;
    t_log* logger;
}args_io_stdout;


typedef struct {
    int pid;
    int cpu_fd;
    uint64_t dispatch_id;
} t_args_quantum;

typedef struct {
    t_pcb* pcb;
    int socket_cpu;
    t_log* logger;
} t_args_ejecucion;

void* planificador_corto_plazo(void *args);
void* thread_quantum(void* args);
void* atender_ejecucion_proceso(void* args);
int resolver_syscall(op_code codp, t_pcb *pcb, int socket_cpu, t_log *logger);
void buscar_cpu_usada(int socket);
void liberar_cpu(int socket);
int tomar_cpu_para_pcb(t_pcb *pcb, uint64_t *dispatch_id);
t_pcb *iniciarPcb(t_pcb *pcb, t_log *logger);
void ejecutar_compactacion(t_log *logger);
void cmn_verificar_preemption(t_pcb* pcb_nuevo, t_log* logger);
t_pcb* cmn_obtener_siguiente(void);   // busca el pcb más prioritario en colas_cmn
void *hilo_asincrono_stdout(void *args);

#endif