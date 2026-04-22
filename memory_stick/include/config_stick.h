#ifndef CONFIG_STICK_
#define CONFIG_STICK_

#include <stdio.h>

#include <stdlib.h>
#include <string.h>
#include <commons/config.h>
typedef struct
{
    char *ip_kernel_memory;
    char *puerto_kernel_memory;
    char *ip_memory_stick;
    char *puerto_memory_stick;
    char *log_level;

}t_config_stick;


extern t_config_stick config;

void crear_config(char* archivo_config);
char*  obtener_ip_kernel_memory();
char*  obtener_puerto_kernel_memory();
char* obtener_ip_memory_stick();
char*  obtener_puerto_memory_stick();
char*  obtener_log_level();

#endif