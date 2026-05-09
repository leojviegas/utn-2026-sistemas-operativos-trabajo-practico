#ifndef MMU_H_
#define MMU_H_

#include <stdint.h>
#include <commons/log.h>
#include <utils/contexto.h> //Archivo con la estrucutra del Registro


// Declaramos que esta variable existe de forma global
extern int tam_max_segmento_global;

uint32_t traducir_direccion(uint32_t dir_logica, int tam_a_leer, t_contexto* contexto, t_log* logger);

#endif