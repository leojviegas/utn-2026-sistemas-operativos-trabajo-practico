#ifndef CONFIG_KERNEL_
#define CONFIG_KERNEL_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <commons/config.h>

typedef enum {
    ALGORITMO_FIFO,
    ALGORITMO_RR,
    ALGORITMO_CMN,
    ALGORITMO_DESCONOCIDO
} t_algoritmo_planificacion;

typedef struct
{
    char *ip_kernel_memory;
    char *puerto_kernel_memory;
    char *puerto_kernel_scheduler;
    char *ip_kernel_scheduler;
    char *log_level;
    t_algoritmo_planificacion algoritmo_planificacion;
    int suspension_timeout;
    int rr_quantum;
    char** queues_algorithms;
    int num_queues;
    bool queue_preemption;

}t_config_kernel_scheduler;


extern t_config_kernel_scheduler config;

void crear_config(char* archivo_config);
char*  obtener_ip_kernel_memory();
char*  obtener_puerto_kernel_memory();
char*  obtener_log_level();
char* obtener_puerto_kernel_scheduler();
char* obtener_ip_kernel_scheduler();
t_algoritmo_planificacion obtener_algoritmo_planificacion();
int obtener_suspension_timeout();
int obtener_rr_quantum();
char** obtener_queues_algorithms();
int    obtener_num_queues();
bool   obtener_queue_preemption();
char*  obtener_algoritmo_cola(int prioridad);
void   destruir_config();

#endif