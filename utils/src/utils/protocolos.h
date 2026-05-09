#ifndef PROTOCOLO_H_
#define PROTOCOLO_H_

#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/socket.h>
#include "contexto.h"


typedef enum{
    MENSAJE,
    HANDSHAKE_KERNEL_SCHEDULER,
    HANDSHAKE_MEMORY_STICK,
    HANDSHAKE_CPU,
    HANDSHAKE_IO,
    HANDSHAKE_SWAP,

    //Operaciones del IO
    SLEEP,
    STDIN,
    MENSAJE_STDIN,
    STDOUT,
    FIN_IO,
    
    // Operaciones de contexto y ejecucion
    PEDIR_CONTEXTO,
    ACTUALIZAR_CONTEXTO,
    DISPATCH,
    FETCH_INSTRUCCION,
    INTERRUPCION,
    PROCESS_EXIT

}op_code;


typedef struct {
	int size;
	void* stream;
} t_buffer;

typedef struct {
	op_code opCode;
	t_buffer* buffer;
} t_paquete;


t_paquete* crear_paquete(op_code codp);
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void eliminar_paquete(t_paquete* paquete);
bool enviar_paquete(t_paquete* paquete, int socket_cliente);


op_code obtener_op_code(int socket_cliente);
void* obtener_payload(int socket_cliente);
void destruir_payload(void* payload);
int obtener_size(void* payload, int* ofsset);
int obtener_un_entero(void* payload, int* offset);
char* obtener_un_string(void *payload, int* offset);
void* obtener_un_void(void* payload, int* offset);



bool send_mensajeConexion(int socket_cliente, char* mensaje);
bool recv_mensajeConexion(int socket_cliente, char**mensaje);

bool send_mensaje_handshake(int socket_cliente, int handshake, int dato_modulo);
bool recv_mensaje_handshake(int socket, int *dato_modulo);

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

bool send_pedir_contexto(int socket, int pid);
bool enviar_contexto_a_memoria(int socket, t_contexto* contexto);

t_contexto* recibir_contexto(int socket);

bool send_pedir_instruccion(int socket, uint32_t pid, uint32_t pc);
char* recibir_instruccion(int socket);

bool recv_dispatch(int socket, int *pid);
bool send_desalojo_por_interrupcion(int socket, uint32_t pid);

bool send_exit_proceso(int socket, uint32_t pid);

#endif
