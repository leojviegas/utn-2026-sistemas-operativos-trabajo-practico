#ifndef CONTEXTO_H_
#define CONTEXTO_H_

#include <stdint.h>
#include <commons/collections/list.h>

typedef struct { //PROPUESTA PARA ARMAR LOS SEGMENTOS
    uint32_t id_segmento;
    uint32_t base;
    uint32_t limite;
} t_segmento;

typedef struct {
    /*
    NOTA:
        Incluir el PID en el contexto nos permite que la CPU sepa siempre a que proceso esta ejecutando. Ayuda a simplificar 
        el pasaje de parametros en el ciclo de instruccion y las syscalls
    */
    uint32_t pid; 
    uint32_t pc; // Program Counter
    // Registros de 1 byte
    uint8_t ax;
    uint8_t bx;
    uint8_t cx;
    uint8_t dx;
    // Registros de 4 bytes
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t si;
    uint32_t di;

    //Tabla de segmentos
    t_list* tabla_segmentos; //Es una lista de t_segmento
} t_contexto;

void destruir_contexto(t_contexto* contexto);

#endif