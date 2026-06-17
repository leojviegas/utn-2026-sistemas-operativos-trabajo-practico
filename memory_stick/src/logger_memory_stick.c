#include "../include/logger_memory_stick.h"
#include "../include/config_memory_stick.h"
#include <stdlib.h>

t_log* logger = NULL;

void crear_logger() {
    logger = log_create("memory_stick.log", "memory_stick", 1, log_level_from_string(obtener_log_level()));
}

void destruir_logger() {
    if (logger != NULL) {
        log_destroy(logger);
        logger = NULL;
    }
}
