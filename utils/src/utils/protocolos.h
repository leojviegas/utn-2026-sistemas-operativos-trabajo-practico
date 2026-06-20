#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_

#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/socket.h>
#include <commons/collections/list.h>
#include "contexto.h"
#include "fragmento_stick.h"


typedef enum {
    KERNEL_SCHEDULER,
    KERNEL_MEMORY,
    CPU,
    MEMORY_STICK,
    SWAP,
    IO,
    NULL_CLIENTE // Para identificar que no se ha recibido un handshake válido
}tipo_cliente;
typedef enum{
    MENSAJE,
    HANDSHAKE_KERNEL_SCHEDULER,
    HANDSHAKE_MEMORY_STICK,
    HANDSHAKE_MEMORY_STICK_REQ,
    HANDSHAKE_MEMORY_STICK_PUSH,
    HANDSHAKE_CPU,
    HANDSHAKE_IO,
    HANDSHAKE_SWAP,
    NUEVA_MEMORIA_CONECTADA,

    //mensajes entre kernel memory y el swap
    ESCRIBIR_BLOQUE_SWAP,
    LEER_BLOQUE_SWAP,
    BLOQUE_SWAP_LEIDO,
    ESCRITURA_SWAP_OK,

    //Operaciones del IO
    SLEEP,
    STDIN,
    MENSAJE_STDIN,
    STDOUT,
    FIN_IO,
    
    // Operaciones de contexto y ejecucion
    PEDIR_CONTEXTO,
    CONTEXTO,
    DISPATCH,
    FETCH_INSTRUCCION,
    INTERRUPCION,
    PROCESS_EXIT,
    DESALOJO_PRIORIDAD,

    //Mensaje entre largo plazo y kernel memory
    BLUE_SCREEN,
    NUEVA_MEMORIA_DISPONIBLE,
    ESTRUCTURAS_LIBERADAS,

    //Interrupcion
    COMPACTACION_FINALIZADA,

    //Mensajes entre corto plazo y kernel memory
    INIT_PROC,
    PROC_INIT,
    PEDIDO_LECTURA_EN_MEMORIA,
    PEDIDO_ESCRITURA_EN_MEMORIA,
    ENVIO_DE_DATO,
    DESALOJO_POR_COMPACTACION_FINALIZADO,
    OUT_OF_MEMORY,
    DESALOJO,
    

    //Mensajes entre corto plazo y cpu
    EXECUTE_PROC,
    MUTEX_CREATE,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MEM_ALLOC,
    MEM_ALLOC_OK,
    MEM_FREE,
    MEM_FREE_OK,

    STRUCT,

    NUEVO_MEMSTICK,
    LECTURA_MS,
    DATOS_MS,
    ESCRITURA_MS,
    OK_MS,

    //Mensajes entre medio plazo y kernel memory
    DESUSPENDER_PROCESO,
    SUSPENDER_PROCESO,

    //Handhsakes para req/resp y pushes
    HANDSHAKE_KS_REQ,
    HANDSHAKE_KS_PUSH,

    //Mensajes entre KM y MS
    MEM_STICK_READ,
    MEM_STICK_READ_OK,
    MEM_STICK_WRITE,
    MEM_STICK_WRITE_OK,
    MEM_STICK_ERR,

    //Resolucion de direccion fisica: CPU pide a KM que fragmente
    RESOLVER_DIRECCION_FISICA,
    FRAGMENTOS_DIRECCION_FISICA

}op_code;


typedef struct {
	int size;
	void* stream;
} t_buffer;

typedef struct {
	op_code opCode;
	t_buffer* buffer;
} t_paquete;


typedef enum {
    PROC_CREADO_OK = 0, //exitoso
    PROC_CREADO_ERROR = -1 // fallo al crear
} t_resultado_proc;

typedef enum {
    DESUSPENSION_SIN_ESPACIO = 0, //no hay espacio, el proceso sigue en SWAP
    DESUSPENSION_OK = 1 //segmentos restaurados en memoria, va a pasar a ready
} t_resultado_desuspension;

typedef enum {
    MEM_STICK_ERR_RECV = -1,
    MEM_STICK_ERR_RANGO_INVALIDO = -2
} t_mem_stick_error;

#define SE_REQUIERE_DESALOJO_POR_COMPACTACION -1


t_paquete* crear_paquete(op_code codp);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void eliminar_paquete(t_paquete* paquete);
bool enviar_paquete(t_paquete* paquete, int socket_cliente);


op_code obtener_op_code(int socket_cliente);
void* obtener_payload(int socket_cliente);
void destruir_payload(void* payload);
int obtener_size(void* payload, int* ofsset);
int obtener_un_entero(void* payload, int* offset);
uint32_t obtener_un_uint32(void* payload, int* offset);
uint8_t obtener_un_uint8(void* payload, int* offset);
t_segmento* obtener_un_segmento(void* payload, int* offset);
char* obtener_un_string(void *payload, int* offset);
void* obtener_un_void(void* payload, int* offset);


bool send_mensajeConexion(int socket_cliente, char* mensaje);
bool recv_mensajeConexion(int socket_cliente, char**mensaje);

bool send_mensaje_handshake(int socket_cliente, int handshake, int dato_modulo);
bool recv_mensaje_handshake(int socket, int *dato_modulo);

bool send_mensaje_handshake_io(int socket, int handshake, char* dato_modulo);
bool recv_mensaje_handshake_io(int socket, char **dato_modulo);


bool send_stdin(int socket, int pid, int cant_bytes);
bool recv_stdin(int socket, int *pid,int *cant_bytes);
bool recv_mensaje_stdin(int socket, int *pid,char **mensaje_enviar);
bool send_mensaje_stdin(int socket, int pid, char* mensaje_enviar);

bool send_stdout(int socket, int pid, char*mensaje);
bool recv_stdout(int socket,int *pid,char **mensaje);

bool recv_sleep(int socket_cliente,int *pid, int *tiempo_de_espera);
bool send_sleep(int socket, int pid, int tiempo_de_espera);

bool recv_fin_io(int socket, int *pid);
bool send_fin_io(int socket, int pid);

// CPU <-> Kernel Memory / Kernel Scheduler
bool send_pedir_contexto(int socket, int pid);
bool send_contexto(int socket, t_contexto* contexto);
bool recv_contexto(int socket, t_contexto** contexto_ptr);
bool send_pedir_instruccion(int socket, uint32_t pid, uint32_t pc);
char* recibir_instruccion(int socket);

//bool recv_dispatch(int socket, int *pid); //DEPRECADO, USA "send_executar_proceso_en_cpu"

//TODO CORREGIRLO
//bool send_desalojo_cpu(int socket_ks, uint32_t pid, op_code cop);

bool send_desalojo_quantum(int socket, uint32_t pid);
bool recv_desalojo_quantum(int socket, uint32_t *pid);

bool send_desalojo_prioridad(int socket, uint32_t pid);
bool recv_desalojo_prioridad(int socket, uint32_t *pid);


// ============================Kernel Scheduler(LARGO PLAZO) <-> Kernel Memory============================
bool send_blue_screen(int socket);
// ============================Kernel Scheduler(LARGO PLAZO) <-> Kernel Memory============================




// ==============================Kernel Scheduler(CORTO PLAZO) <-> Kernel Memory================================
bool send_init_proc(int socket, int pid, char* path);
bool recv_init_proc(int socket, int *pid, char**path);

bool recv_proceso_creado(int socket, int *resultado_segmento);
bool send_proceso_creado(int socket, int resultado_segmento);

char *pedir_datos(int socket, int pid, int direccion_logica, int tamanio_a_leer);
bool recv_pedir_dato_memoria(int socket, int *pid, int *dir_fisica, int *tamanio_a_leer);
bool send_pedir_dato_memoria(int socket, int pid, int dir_fisica, int tamanio_a_leer);
bool recv_dato_memoria_encontrado(int socket, void** dato_memoria, int* tamanio);
bool send_dato_memoria_encontrado(int socket, void* dato_memoria, int tamanio);

bool recv_guardar_dato_memoria(int socket, int *pid, int *dir_fisica, void **dato_memoria, int* tamanio);
bool send_guardar_dato_memoria(int socket, int pid, int dir_fisica, void *dato_memoria, int tamanio);


int solicitar_memoria(int socket, int pid ,uint32_t id_segmento, int tamanio_segmento);
bool send_allocar_memoria(int socket, int pid, uint32_t id_segmento, int tamanio_segmento);
bool recv_allocar_memoria(int socket, int* pid, uint32_t* id_segmento, int* tamanio_segmento);
bool send_segmento_alloqueado_en_memoria(int socket, int direccion_segmento);
bool recv_segmento_alloqueado_en_memoria(int socket, int *direccion_segmento);

bool send_liberar_espacio_en_memoria(int socket, int pid, int id_segmento);
bool recv_liberar_espacio_en_memoria(int socket, int *pid, int *id_segmento);

bool send_memoria_de_segmento_liberada(int socket, int tamanio_liberado);
bool recv_memoria_de_segmento_liberada(int socket, int *tamanio_liberado);

bool send_nueva_memoria_disponible(int socket, int memoria_nueva, int memoria_total);
bool recv_nueva_memoria_disponible(int socket, int *memoria_nueva, int *memoria_total);

bool recv_liberar_todas_las_estructuras(int socket);
bool send_liberar_todas_las_estructuras(int socket);

bool send_liberar_estructuras(int socket, int pid);
bool recv_liberar_estructuras(int socket, int *pid);

bool send_compactacion_kernel_memory(int socket);
bool recv_compactacion_kernel_memory(int socket);

bool send_fin_compactacion_kernel_memory(int socket);
bool recv_fin_compactacion_kernel_memory(int socket);
bool send_out_of_memory(int socket);

// ==============================Kernel Scheduler(CORTO PLAZO) <-> Kernel Memory================================



// ==============================Kernel Scheduler(CORTO PLAZO) <-> CPU============================================
bool send_executar_proceso_en_cpu(int socket, int pid);
bool recv_executar_proceso_en_cpu(int socket, int* pid);

bool recv_sleep_cpu(int socket, int *pid, int *tiempo_durmiendo);
bool send_sleep_cpu(int socket, int pid, int tiempo_durmiendo);

bool recv_stdin_cpu(int socket, int *pid, int *tamanio_a_leer, int *direccion_logica);

bool recv_stdin_o_stdout_cpu(int socket, int *pid, int *tamanio_a_leer, int *direccion_fisica);
bool send_stdin_o_stdout_cpu(int socket, op_code handshake, int pid, int tamanio_a_leer, int direccion_fisica);

bool recv_exit_cpu(int socket, int *pid);
bool send_exit_cpu(int socket, int pid);

bool recv_mutex_cpu(int socket, int *pid, char **nombre_mutex);
bool send_mutex_cpu(int socket, int pid, char *nombre_mutex, op_code handshake);

bool recv_mutex_create_cpu(int socket, int *pid, char **nombre_mutex);
bool send_mutex_create_cpu(int socket, int pid, char *nombre_mutex);
bool recv_mutex_lock_cpu(int socket, int *pid, char **nombre_mutex);
bool send_mutex_lock_cpu(int socket, int pid, char *nombre_mutex);
bool recv_mutex_unlock_cpu(int socket, int *pid, char **nombre_mutex);
bool send_mutex_unlock_cpu(int socket, int pid, char *nombre_mutex);

bool recv_new_process_cpu(int socket, int *pid ,char** path, int *prioridad);
bool send_new_process_cpu(int socket, int pid ,char *path, int prioridad);

bool recv_mem_alloc_cpu(int socket,int *pid,uint32_t *id_segmento, int *tamanio_segmento);
bool send_mem_alloc_cpu(int socket, int pid, uint32_t id_segmento, int tamanio_segmento);

bool send_mem_alloqueada_cpu(int socket, int pid, int id_segmento);
bool recv_mem_alloqueada_cpu(int socket,int *pid,int *direccion_logica_nuevo_registro);

bool send_mem_free_cpu(int socket,int pid,int id_segmento);
bool recv_mem_free_cpu(int socket, int *pid, int *id_segmento);

bool send_desalojo_cpu(int socket, int pid);
bool recv_desalojo_cpu(int socket, int *pid);
// ==============================Kernel Scheduler(CORTO PLAZO) <-> CPU============================================



// ================================Kernel Scheduler (MEDIO PLAZO) y Kernel Memory=================================
bool send_desuspender_proceso(int socket, int pid);
bool recv_desuspender_proceso(int socket, int *pid);

bool send_resultado_desuspension(int socket, int resultado);
bool recv_resultado_desuspension(int socket, int *resultado);

bool send_suspender_proceso(int socket, int pid);
bool recv_suspender_proceso(int socket, int *pid);
// ================================Kernel Scheduler (MEDIO PLAZO) y Kernel Memory=================================

// Misc
//bool send_struct(int socket, prueba x);
//bool recv_struct(int socket, prueba *x);

// ================================Kernel Memory y Memory Sticks=================================
bool send_mem_stick_read(int socket, int offset_local, int tam);
bool recv_mem_stick_read(int socket, int* offset_local, int* tam);

bool send_mem_stick_read_ok(int socket, void*content, int tam);
bool recv_mem_stick_read_ok(int socket, void** content, int* tam);

bool send_mem_stick_write(int socket, int offset_local, void* content, int tam);
bool recv_mem_stick_write(int socket, int* offset_local, void** content, int* tam);

bool send_mem_stick_write_ok(int socket);
bool recv_mem_stick_write_ok(int socket);

bool send_mem_stick_err(int socket, t_mem_stick_error error_code);
bool recv_mem_stick_err(int socket, t_mem_stick_error* error_code);


// CPU <-> Memory Stick
bool send_lectura_ms(int socket, uint32_t offset, uint32_t tam);
//bool send_dato_ms(int socket, void* datos, uint32_t tam);
bool recv_dato_ms(int socket, void* destino, uint32_t tam);
bool send_escritura_ms(int socket, uint32_t offset, uint32_t tam, void* datos);
bool recv_ok_ms(int socket);

bool recv_nuevo_memstick(int socket, char** ip, char** puerto, uint32_t* base, uint32_t* limite);

// Handshake extendido de Memory Stick hacia KM (incluye IP y puerto para que CPU pueda conectarse)
bool send_handshake_memory_stick(int socket, int tamanio, char* ip, char* puerto);
bool recv_handshake_memory_stick(int socket, int* tamanio, char** ip, char** puerto);

// CPU pide a KM que resuelva una direccion fisica en fragmentos por stick
bool send_resolver_direccion_fisica(int socket, uint32_t dir_fisica, int tamanio);
bool recv_resolver_direccion_fisica(int socket, uint32_t* dir_fisica, int* tamanio);

// KM responde con la lista de fragmentos (t_list* de t_fragmento_stick*)
bool send_fragmentos_direccion_fisica(int socket, t_list* fragmentos);
t_list* recv_fragmentos_direccion_fisica(int socket);

#endif
