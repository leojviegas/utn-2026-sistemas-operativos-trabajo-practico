#ifndef PLANIFICADOR_CORTO_PLAZO
#define PLANIFICADOR_CORTO_PLAZO

#include <commons/log.h>
#include "config_kernel.h"
#include "colas_estado.h"
#include "iniciar_modulos.h"
#include <utils/protocolos.h>
#include <stdint.h>

#define RESULTADO_EXITOSO 1

typedef struct 
{
    t_log* logger;

}args_planificador_corto_plazo;



void* planificador_corto_plazo(void *args);


#endif