#ifndef PLANIFICADOR_LARGO_PLAZO
#define PLANIFICADOR_LARGO_PLAZO

#include <commons/log.h>
#include "colas_estado.h"
#include "iniciar_modulos.h"

typedef struct{
    t_log*logger;

}args_planificador_largo_plazo;


void *planificador_largo_plazo(void *args);

#endif