#include "../include/config_kernel_scheduler.h"

t_config_kernel_scheduler config; 

void crear_config(char* archivo_config){
    t_config* config_temporal = config_create(archivo_config);
    if (config_temporal == NULL){
        fprintf(stderr, "ERROR: Archivo de configuración no encontrado en: \"%s\"\n", archivo_config);
        return;
    }

    

    config.ip_kernel_memory = strdup(config_get_string_value(config_temporal, "IP"));
    config.puerto_kernel_memory = strdup(config_get_string_value(config_temporal, "PUERTO"));
    config.log_level = strdup(config_get_string_value(config_temporal, "LOG_LEVEL"));

    config_destroy(config_temporal);
};

char* obtener_ip_kernel_memory(){
    return config.ip_kernel_memory;
}

char*  obtener_puerto_kernel_memory(){
    return config.puerto_kernel_memory;
}

char* obtener_log_level(){
    return config.log_level;
}