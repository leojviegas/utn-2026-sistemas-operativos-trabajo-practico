#ifndef PLANIFICADOR_CORTO_PLAZO
#define PLANIFICADOR_CORTO_PLAZO

#include <commons/log.h>
#include "config_kernel.h"
#include "colas_estado.h"
#include "iniciar_modulos.h"
#include "mutexs.h"
#include "planificador_largo_plazo.h"
#include <utils/protocolos.h>

#include <stdint.h>
#include <unistd.h>
#include <stdbool.h>

#define RESULTADO_EXITOSO 1

typedef struct
{
    t_log* logger;

}args_planificador_corto_plazo;


// Pasamos el pid en vez del PCB porque el PCB podria ser destruido
// mientras el hilo asincrono sigue en pedir_datos.
typedef struct{
    int pid;
    int direccion;
    int tamanio;
    t_log* logger;
}args_io_stdout;


typedef struct {
    int pid;
    int cpu_fd;
} t_args_quantum;

// Mutex y flag para serializar compactaciones.
// Sin esto, dos hilos que disparen MEM_ALLOC con fragmentacion al mismo tiempo
// lanzarian dos compactaciones en paralelo y se pisarian.
extern pthread_mutex_t mutex_compactacion;
extern volatile bool compactacion_en_curso;

void* planificador_corto_plazo(void *args);
void* contador_de_tiempo_en_block(void* args);
void* thread_quantum(void* args);
void  resolver_syscall(op_code codp, t_pcb *pcb, int socket_cpu, t_log *logger);
void buscar_cpu_usada(int socket);
void liberar_cpu(int socket);
t_pcb* preparar_proceso(t_pcb *pcb, t_log *logger, int socket);
void ejecutar_compactacion(t_log *logger, int socket);
void *hilo_asincrono_stdout(void *args);
void inicializar_compactacion();

#endif
