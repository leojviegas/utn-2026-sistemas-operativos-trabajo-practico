#include "../include/mmu.h"
#include <utils/protocolos.h>
#include <math.h>

bool traducir_direccion(uint32_t dir_logica, int tam_a_leer, t_contexto* contexto, t_log* logger, uint32_t* dir_fisica_final){
    
    //Traducir direccion logica
    uint32_t num_segmento = dir_logica / tam_max_segmento_global;
    uint32_t desplazamiento_segmento = dir_logica % tam_max_segmento_global;

    t_segmento* segmento_encontrado = NULL;

    //Busca el segmento en la tabla de segmentos del contexto
    for(int i = 0; i < list_size(contexto->tabla_segmentos); i++) {
            t_segmento* seg = list_get(contexto->tabla_segmentos, i);
            if(seg->id_segmento == num_segmento) {
                segmento_encontrado = seg;
                break;
            }
    }

    //Control de error: el proceso intento acceder a un segmento que no tiene
    if (segmento_encontrado == NULL) {
            log_error(logger, "MMU: El segmento %u no existe en la tabla", num_segmento);
            return false;
    }

    //Control de error: limite de segmento rebasado
    if((segmento_encontrado->base + desplazamiento_segmento + tam_a_leer) > segmento_encontrado->limite){
        log_error(logger, "MMU: Segmentation Fault - dir. logica %u (Seg: %u)", dir_logica, num_segmento);
        return false;
    }

    //Calculomos direccion fisica final
    uint32_t dir_fisica = segmento_encontrado->base + desplazamiento_segmento;
    log_info(logger, "MMU: Dir. Logica: %u traducida a la Dir. Fisica: %u", dir_logica, dir_fisica);

    *dir_fisica_final = dir_fisica;
    return true;
}

t_info_stick* buscar_stick_por_direccion(uint32_t dir_fisica_global, uint32_t* offset_local){
    t_info_stick* stick_encontrado = NULL;

    pthread_mutex_lock(&mutex_lista_sticks);
    for (int i = 0; i < list_size(lista_memory_sticks); i++) {
        t_info_stick* memstick = list_get(lista_memory_sticks, i);
        if (dir_fisica_global >= memstick->base_fisica && dir_fisica_global <= memstick->limite_fisico) {
            stick_encontrado = memstick;
            *offset_local = dir_fisica_global - memstick->base_fisica;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_sticks);

    return stick_encontrado;
}

bool mmu_leer(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* destino, t_contexto* contexto, t_log* logger) {
    uint32_t dir_fisica_global;

    if(!traducir_direccion(dir_logica, tam, contexto, logger, &dir_fisica_global)){
        return false; //Error de segmentacion
    }

    uint32_t bytes_leidos = 0;
    while(bytes_leidos < tam){
        uint32_t offset_local;
        t_info_stick *memstick = buscar_stick_por_direccion(dir_fisica_global + bytes_leidos, &offset_local);

        if(memstick == NULL){   
            log_error(logger, "MMU: Error - La dir. fisica %u esta fuera de rango", dir_fisica_global+bytes_leidos);
        }

        //Calculo de cuyantos bytes quedan en el stick antes de saltar al siguiente
        uint32_t max_en_este_stick = (memstick->limite_fisico - memstick->base_fisica +1) - offset_local;
        uint32_t a_leer = fmin(tam-bytes_leidos, max_en_este_stick);

        if(!send_lectura_ms(memstick->socket_fd, offset_local, a_leer)) return false;
        if(!recv_dato_ms(memstick->socket_fd, destino+bytes_leidos,a_leer)) return false;

        bytes_leidos += a_leer;
    }

    uint32_t valor_leido = 0;
    if(tam <= 4) memcpy(&valor_leido, destino, tam);
    log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u - Valor: %u", pid, dir_fisica_global, valor_leido);
    return true;
}

bool mmu_escribir(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* origen, t_contexto* contexto, t_log* logger){
    uint32_t dir_fisica_global;

    if(!traducir_direccion(dir_logica, tam, contexto, logger, &dir_fisica_global)){
        return false;
    }

    uint32_t bytes_escritos = 0;
    while(bytes_escritos < tam){
        uint32_t offset_local;
        t_info_stick* memstick = buscar_stick_por_direccion(dir_fisica_global+bytes_escritos, &offset_local);

        if(memstick == NULL) {
            log_error(logger, "MMU: Error - La dir. fisica %u esta fuera de rango", dir_fisica_global);
            return false;
        }

        uint32_t max_en_este_stick = (memstick->limite_fisico - memstick->base_fisica +1) - offset_local;
        uint32_t a_escribir = fmin(tam-bytes_escritos, max_en_este_stick);

        if(!send_escritura_ms(memstick->socket_fd, offset_local, a_escribir, origen+bytes_escritos)) return false;

        //Checkeo del resultado de la escritura en el ms
        if(!recv_ok_ms(memstick->socket_fd)){
            log_error(logger, "MMU: Error al escribir en el Memory Stick");
            return false;
        }

        bytes_escritos += a_escribir;

    }

    uint32_t valor_escrito = 0;
    if(tam <= 4) memcpy(&valor_escrito, origen, tam);
    log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u - Valor: %u", pid, dir_fisica_global, valor_escrito);
    return true;
}