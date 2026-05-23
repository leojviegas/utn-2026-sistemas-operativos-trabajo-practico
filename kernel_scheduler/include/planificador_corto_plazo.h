#ifndef PLANIFICADOR_CORTO_PLAZO
#define PLANIFICADOR_CORTO_PLAZO

#include <commons/log.h>
#include "config_kernel.h"
#include "colas_estado.h"
#include "iniciar_modulos.h"
#include "mutexs.h"
#include <utils/protocolos.h>

#include <stdint.h>
#include <unistd.h>

#define RESULTADO_EXITOSO 1

typedef struct 
{
    t_log* logger;

}args_planificador_corto_plazo;


typedef struct{
    t_pcb* pcb;
    int direccion;
    int tamanio;
}args_io_stdout;


typedef struct {
    int pid;
    int cpu_fd;
} t_args_quantum;

void* planificador_corto_plazo(void *args);
void* contador_de_tiempo_en_block(void* args);
void* thread_quantum(void* args);
void  resolver_syscall(op_code codp, t_pcb *pcb, int socket_cpu, t_log *logger);
void buscar_cpu_usada(int socket);
void liberar_cpu(int socket);
t_pcb* preparar_proceso(t_pcb *pcb, t_log *logger, int socket);
void ejecutar_compactacion(t_log *logger,int socket);
void *hilo_asincrono_stdout(void *args);

#endif