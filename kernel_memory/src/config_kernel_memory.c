#include "../include/config_kernel_memory.h"

t_config_kernel_memory config; 

void crear_config(char* archivo_config){
    t_config* config_temporal = config_create(archivo_config);
    if (config_temporal == NULL){
        fprintf(stderr, "ERROR: Archivo de configuración no encontrado en: \"%s\"\n", archivo_config);
        return;
    }

    

    config.ip_kernel_memory = strdup(config_get_string_value(config_temporal, "IP_KERNEL_MEMORY"));
    config.puerto_kernel_memory = strdup(config_get_string_value(config_temporal, "PUERTO_KERNEL_MEMORY"));
    config.log_level = strdup(config_get_string_value(config_temporal, "LOG_LEVEL"));
    config.segment_max_size = config_get_int_value(config_temporal, "SEGMENT_MAX_SIZE");


    config_destroy(config_temporal);
    return;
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

int obtener_segment_max_size(){
    return config.segment_max_size;
}



