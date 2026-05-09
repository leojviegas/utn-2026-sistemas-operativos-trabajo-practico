#include "contexto.h"
#include <stdlib.h>

void destruir_contexto(t_contexto* contexto){
    if(contexto->tabla_segmentos != NULL){//Destruye la lista de segmentos y la memoria interna de c/u
        list_destroy_and_destroy_elements(contexto->tabla_segmentos, free); 
    }

    free(contexto); //Libera la estructura del contexto
}