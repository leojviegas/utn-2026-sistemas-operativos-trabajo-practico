#ifndef MMU_H_
#define MMU_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/log.h>
#include <utils/contexto.h> //Archivo con la estrucutra del Registro
#include <pthread.h>
#include <commons/collections/list.h>

typedef struct{
    uint32_t id;
    uint32_t base_fisica;
    uint32_t limite_fisico;
    uint32_t socket_fd;
} t_info_stick;

extern t_list* lista_memory_sticks;
extern pthread_mutex_t mutex_lista_sticks;

// Declaramos que esta variable existe de forma global
extern int tam_max_segmento_global;

bool traducir_direccion(uint32_t dir_logica, int tam_a_leer, t_contexto* contexto, t_log* logger, uint32_t* dir_fisica_final);
t_info_stick* buscar_stick_por_direccion(uint32_t dir_fisica_global, uint32_t* offset_local);
bool mmu_leer(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* destino, t_contexto* contexto, t_log* logger);
bool mmu_escribir(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* origen, t_contexto* contexto, t_log* logger);

#endif