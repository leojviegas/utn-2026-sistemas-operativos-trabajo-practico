#ifndef MMU_H_
#define MMU_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/log.h>
#include <utils/contexto.h>
#include <utils/protocolos.h>
#include <pthread.h>
#include <commons/collections/list.h>

/*
 * Cache de conexiones de CPU a Memory Sticks.
 * CPU conecta a un stick la primera vez que lo necesita y guarda el socket aqui.
 * id_stick es la clave: asignado por KM, unico por stick.
 * ip/puerto se usan solo para conectarse si aun no hay socket.
 */
typedef struct {
    int    id_stick;   // ID logico asignado por KM (clave del cache)
    char*  ip;         // IP del Memory Stick (para conectarse si no hay socket aun)
    char*  puerto;     // Puerto del Memory Stick
    int    socket_fd;  // Socket real CPU → MS (fd activo una vez conectado)
} t_conexion_stick;

extern t_list*          lista_memory_sticks; // cache de t_conexion_stick*
extern pthread_mutex_t  mutex_lista_sticks;
extern int              tam_max_segmento_global;
extern t_log*           logger;
extern char*            id_cpu_global;

bool traducir_direccion(uint32_t dir_logica, int tam_a_leer, t_contexto* contexto, t_log* logger, uint32_t* dir_fisica_final);

// Busca o crea la conexion al stick indicado por el fragmento
int obtener_socket_stick(t_fragmento_stick* fragmento);

bool mmu_leer(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* destino, t_contexto* contexto, t_log* logger, int socket_km);
bool mmu_escribir(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* origen, t_contexto* contexto, t_log* logger, int socket_km);

#endif
