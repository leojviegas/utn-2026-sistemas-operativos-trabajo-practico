#ifndef GESTION_MEMORIA_H_
#define GESTION_MEMORIA_H_

#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <commons/config.h>
#include <commons/string.h>
#include <utils/contexto.h>
#include "../include/logger_kernel_memory.h"
 #include <semaphore.h>
#include "main.h"

#include "procesos.h"


//extern uint64_t MEMORIA_REAL_TOTAL;


// MEMORY STICK
typedef struct {
    int id_stick;
    int tamanio;
    int socket_cliente;
    sem_t semaforo_para_respuesta;
    char* ultimo_dato_leido;
} t_memory_stick;

//bloques de memoria fisica TOTAL (libre u ocupado). Representan como el kernel memory ve a las sticks (como 1 sola memoria contigua)
typedef enum
{
    LIBRE, //si el bloque es LIBRE, es basicamente un hueco
    OCUPADO // si el bloque es OCUPADO, es un segmento 
} t_tipo_bloque;
typedef struct
{
    t_tipo_bloque tipo;
    uint32_t base;  //la base de un bloque SÍ pertenece a este
    uint32_t limite;//el limite NO. El limite de un bloque es la base del siguiente. 
    
    int pid;    // Solo si está OCUPADO
    int id_segmento; // Solo si está OCUPADO
} t_bloque_de_memoria;

typedef struct
{
    t_tipo_bloque tipo;
    t_segmento segmento; // Solo si está OCUPADO
    int pid;    // Solo si está OCUPADO
    

} t_bloque_de_memoria2;
// =========================================================
// FUNCIONES DE INICIALIZACION
// =========================================================
void inicializar_lista_memory_stick();
void inicializar_lista_bloques_de_memoria();

// =========================================================
// FUNCIONES DE MEMORY STICKS
// =========================================================
t_memory_stick* crear_memory_stick(int tamanio, int socket);
int obtener_nuevo_id_memory_stick();
void agregar_memory_stick_a_lista(t_memory_stick* nuevo_memory_stick);
void eliminar_memory_stick_de_lista(int id_stick);
uint32_t obtener_MEMORIA_REAL_TOTAL();
char* leer_memoria_en_stick(int dir_fisica, int tamanio_a_leer);
char* escribir_memoria_en_stick(int dir_fisica, char* dato_a_guardar);

// =========================================================
// FUNCIONES DE BLOQUES DE MEMORIA
// =========================================================
t_bloque_de_memoria* crear_bloque_memoria(t_tipo_bloque tipo_bloque, uint32_t base, uint32_t limite, int pid, int id_segmento);
t_bloque_de_memoria* crear_bloque_memoria_libre(uint32_t base, uint32_t limite);
t_bloque_de_memoria* crear_bloque_memoria_ocupado(uint32_t base, uint32_t limite, int pid, int id_segmento);
void agregar_bloque_libre_a_lista(int tamanio);
int calcular_tamanio_bloque(t_bloque_de_memoria* bloque);
int obtener_espacio_libre_total_en_memoria();
t_bloque_de_memoria* obtener_bloque_libre_mas_grande();
t_bloque_de_memoria* obtener_bloque_libre_mas_chico_mayor_a_segmento(int tamanio_segmento);
void unir_bloques_libres(t_bloque_de_memoria* bloque);

// =========================================================
// FUNCIONES DE ASIGNACION Y SEGMENTOS
// =========================================================
t_segmento* crear_segmento(uint32_t id_segmento, uint32_t base, uint32_t limite);
int asignar_espacio_en_memoria(int pid, int id_segmento, int tamanio_segmento);
uint32_t colocar_segmento_en_bloque_libre(t_bloque_de_memoria* bloque_libre, int pid, int id_segmento, int tamanio_segmento);
int liberar_espacio_de_la_memoria(int pid, int id_segmento);
void agregar_segmento_a_proceso(int pid, uint32_t id_segmento, uint32_t base_segmento, int tamanio_segmento);
void eliminar_segmento_de_proceso(int pid, uint32_t id_segmento_a_eliminar);

#endif
