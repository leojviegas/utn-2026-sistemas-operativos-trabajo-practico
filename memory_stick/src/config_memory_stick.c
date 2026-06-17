#include "../include/config_memory_stick.h"

t_config_memory_stick config; 

void crear_config(char* archivo_config){
    t_config* config_temporal = config_create(archivo_config);
    if (config_temporal == NULL){
        fprintf(stderr, "ERROR: Archivo de configuración no encontrado en: \"%s\"\n", archivo_config);
        return;
    }

    
    config.ip_memory_stick = strdup(config_get_string_value(config_temporal, "IP_MEMORY_STICK"));
    config.puerto_memory_stick = strdup(config_get_string_value(config_temporal, "PUERTO_MEMORY_STICK"));
    config.ip_kernel_memory = strdup(config_get_string_value(config_temporal, "IP_KERNEL_MEMORY"));
    config.puerto_kernel_memory = strdup(config_get_string_value(config_temporal, "PUERTO_KERNEL_MEMORY"));
    config.log_level = strdup(config_get_string_value(config_temporal, "LOG_LEVEL"));


    config_destroy(config_temporal);
    return;
};

char* obtener_ip_kernel_memory(){
    return config.ip_kernel_memory;
}

char*  obtener_puerto_kernel_memory(){
    return config.puerto_kernel_memory;
}


char* obtener_ip_memory_stick(){
    return config.ip_memory_stick;
}

char*  obtener_puerto_memory_stick(){
    return config.puerto_memory_stick;
}

char* obtener_log_level(){
    return config.log_level;
}



