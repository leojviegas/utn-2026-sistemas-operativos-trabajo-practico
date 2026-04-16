#ifndef CONFIG_KERNEL_SCHEDULER
#define CONFIG_KERNEL_SCHEDULER

#include <stdio.h>
#include <stdlib.h>
#include <commons/config.h>

typedef struct
{
    char *ip_kernel_memory;
    char *puerto_kernel_memory;
    char *log_level;

}t_config_kernel_scheduler;


extern t_config_kernel_scheduler config;

void crear_config(char* archivo_config);
char*  obtener_ip_kernel_memory();
char*  obtener_puerto_kernel_memory();
char*  obtener_log_level();

#endif