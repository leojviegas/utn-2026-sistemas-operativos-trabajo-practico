#ifndef PLANIFICADOR_MEDIO_PLAZO_H
#define PLANIFICADOR_MEDIO_PLAZO_H

#include <commons/log.h>
#include <utils/protocolos.h>
#include "config_kernel.h"
#include "iniciar_modulos.h"
#include "colas_estado.h"
#include <unistd.h>

typedef struct 
{
    t_log *logger; 

}args_planificador_medio_plazo;


typedef struct {
    int pid;
    uint64_t block_id;
} t_args_block;


void* planificador_medio_plazo(void *args);
void* contador_de_tiempo_en_block(void* args);
bool comparador_prioridad_y_tiempo(void* a, void* b);

#endif