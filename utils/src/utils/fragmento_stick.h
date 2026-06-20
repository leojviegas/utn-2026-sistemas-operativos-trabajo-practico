#ifndef FRAGMENTO_STICK_H_
#define FRAGMENTO_STICK_H_

#include <stdlib.h>
#include <string.h>

/*
 * Describe una parte de una operacion de lectura/escritura que recae
 * sobre un Memory Stick especifico.
 *
 * KM construye fragmentos al resolver una direccion fisica global y los
 * envia a CPU via FRAGMENTOS_DIRECCION_FISICA.
 *
 * CPU usa id_stick para buscar en su cache de conexiones (donde guarda
 * el socket_fd real hacia ese stick). El socket_fd NO vive aqui.
 * Si CPU no tiene conexion al stick todavia, usa ip:puerto para conectarse.
 */
typedef struct t_fragmento_stick {
    int    id_stick;     // ID logico del stick (asignado por KM, clave del cache en CPU)
    char*  ip;           // IP donde CPU debe conectarse al stick
    char*  puerto;       // Puerto donde CPU debe conectarse al stick
    int    offset_local; // Posicion dentro del buffer del stick donde empieza la operacion
    int    bytes;        // Cantidad de bytes a leer/escribir en este stick

    void (*destruir)(struct t_fragmento_stick* self);
} t_fragmento_stick;

t_fragmento_stick* crear_fragmento_stick(int id_stick, char* ip, char* puerto, int offset_local, int bytes);

// Funcion libre para usar como destructor en list_destroy_and_destroy_elements
void destruir_fragmento_stick(void* fragmento);

#endif
