#ifndef CONFIG_KERNEL_
#define CONFIG_KERNEL_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <commons/config.h>

typedef struct
{
    char *ip_kernel_memory;
    char *puerto_kernel_memory;
    char *puerto_kernel_scheduler;
    char *ip_kernel_scheduler;
    char *log_level;
    char *planification_algorithm;

}t_config_kernel_scheduler;


extern t_config_kernel_scheduler config;

void crear_config(char* archivo_config);
char*  obtener_ip_kernel_memory();
char*  obtener_puerto_kernel_memory();
char*  obtener_log_level();
char* obtener_puerto_kernel_scheduler();
char* obtener_ip_kernel_scheduler();
char *obtener_algoritmo_planificacion();


#endif