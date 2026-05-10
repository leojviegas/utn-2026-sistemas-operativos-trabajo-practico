#include "./protocolos.h"
#include "./contexto.h"


//----------------------------------------------ARMADO Y SERIALIZADO DE PAQUETES----------------------

//Creo un buffer con el size(payload) y el stream de datos
static void crear_buffer(t_paquete* paquete){
	paquete->buffer = malloc(sizeof(t_buffer));
	paquete->buffer->size = 0;
	paquete->buffer->stream = NULL;
}

//crear paquete le paso el opcode y me da un paquete vacio
t_paquete* crear_paquete(op_code codp) {
	t_paquete* paquete = malloc(sizeof(t_paquete));
	paquete->opCode = codp;
	crear_buffer(paquete);
	return paquete;
}

//al paquete que agrego, le mando el valor que quiero guardar, y el tamanio de ese dato
void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio){

    //defino un nuevo tamanio            tamanio anterior                 nuevo tamanio + tamanio del dato
 	paquete->buffer->stream = realloc(paquete->buffer->stream, paquete->buffer->size + tamanio + sizeof(int));

    //guardo el tamanio del dato
    memcpy(paquete->buffer->stream + paquete->buffer->size, &tamanio, sizeof(int));

    //guardo el dato
	memcpy(paquete->buffer->stream + paquete->buffer->size + sizeof(int), valor, tamanio);

    //aumento el tamanio del buffer
	paquete->buffer->size += tamanio + sizeof(int);
}


void eliminar_paquete(t_paquete* paquete){
    if (paquete == NULL) return;

    if (paquete->buffer != NULL) {
        free(paquete->buffer->stream);
        free(paquete->buffer);
    }
    free(paquete);
}


static void* serializar_paquete(t_paquete* paquete, int bytes){
	void* nuevo_buffer = malloc(bytes);
	int desplazamiento = 0;

	memcpy(nuevo_buffer + desplazamiento, &(paquete->opCode), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(nuevo_buffer + desplazamiento, &(paquete->buffer->size), sizeof(int));
	desplazamiento+= sizeof(int);
	memcpy(nuevo_buffer + desplazamiento, paquete->buffer->stream, paquete->buffer->size);
	desplazamiento+= paquete->buffer->size;

	return nuevo_buffer;
}

bool enviar_paquete(t_paquete* paquete, int socket_cliente){
	int bytes_a_enviar = paquete->buffer->size + 2*sizeof(int);
	void* a_enviar = serializar_paquete(paquete, bytes_a_enviar);
	int bytes_enviados = send(socket_cliente, a_enviar, bytes_a_enviar, 0);
	free(a_enviar);
    eliminar_paquete(paquete);

	if(bytes_enviados != bytes_a_enviar){
		//log_error(logger, "Error al enviar el paquete: %s", strerror(errno));
		return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------



//----------------------------------Deserializacion de paquete--------------------------


op_code obtener_op_code(int socket_cliente){
    op_code codp;
    int bytes_recv = recv(socket_cliente, &codp, sizeof(int), 0);

    if (bytes_recv == -1) return -1; // Error
    if (bytes_recv == 0)  return -1; // Desconexion del otro lado
    if (bytes_recv < sizeof(int)) return -1; // el buffer era mas chico

    return codp;
}


void* obtener_payload(int socket_cliente){
    int size_payload;
    int bytes_recv = recv(socket_cliente, &size_payload, sizeof(int), 0);
    if (bytes_recv == -1) return NULL; // Error
    if (bytes_recv == 0)  return NULL; // Desconexion del otro lado
    if (bytes_recv < sizeof(int)) return NULL; // El buffer era mas chico
    if (size_payload == 0) return NULL; // No hay payload

    void* payload = malloc(size_payload);
    bytes_recv = recv(socket_cliente, payload, size_payload, 0);
    if (bytes_recv == -1) return NULL; // Error
    if (bytes_recv == 0)  return NULL; // Desconexion del otro lado
    if (bytes_recv < size_payload) return NULL; // El buffer era mas chico

    return payload;
}
void destruir_payload(void* payload){
    if (!payload) {
        return;
    }
    free(payload);
}

int obtener_size(void* payload, int* ofsset){
    int size;

    memcpy(&size, payload + *ofsset, sizeof(int));
    *ofsset += sizeof(int);

    return size;
}
int obtener_un_entero(void* payload, int* offset){
    int valor;
    int size;

    size = obtener_size(payload, offset);

    memcpy(&valor, payload + *offset, size);
    *offset += size;
    return valor;
}
char* obtener_un_string(void *payload, int* offset){
    char* caracter;
    int size;

    size = obtener_size(payload, offset);

    caracter = malloc(size);
    memcpy(caracter, payload + *offset, size);
    *offset += size;
    return caracter;
}
void* obtener_un_void(void* payload, int* offset){
    void* datos;
    int size;
    size = obtener_size(payload, offset);
    datos = malloc(size);
    memcpy(datos, payload + *offset, size);
    *offset += size;
    return datos;
}




//----------------------------------------------------------------------------------------
bool recv_mensaje_handshake(int socket, int *dato_modulo){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *dato_modulo = obtener_un_entero(payload, &offset);

    destruir_payload(payload);

    return true;
}



bool send_mensaje_handshake(int socket_cliente, int handshake, int dato_modulo){
    t_paquete *paquete = crear_paquete(handshake);

    agregar_a_paquete(paquete, &dato_modulo, sizeof(int));
    return enviar_paquete(paquete,socket_cliente);
}


bool send_mensajeConexion(int socket_cliente, char* mensaje){
    t_paquete *paquete = crear_paquete(MENSAJE);

    agregar_a_paquete(paquete,mensaje, strlen(mensaje) + 1);

    return enviar_paquete(paquete,socket_cliente);

}

bool recv_mensajeConexion(int socket_cliente, char**mensaje){

    void *payload = obtener_payload(socket_cliente);
    if(payload == NULL) return false;

    int offset = 0;

    *mensaje = obtener_un_string(payload,&offset);

    destruir_payload(payload);

    return true;

}

//----------------------------------------------------------------------IO MENSAJES------------------------------------------------

//----------------------SLEEP-----------------------------------


bool recv_sleep(int socket_cliente,int *pid, int *tiempo_de_espera){

    void *payload = obtener_payload(socket_cliente);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *tiempo_de_espera = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;
}

bool send_sleep(int socket, int pid, int tiempo_de_espera){
    t_paquete* paquete = crear_paquete(SLEEP);

    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete,&tiempo_de_espera,sizeof(int));

    return enviar_paquete(paquete,socket);
}

//----------------------STDOUT-----------------------------------

bool recv_stdout(int socket,int *pid,char **mensaje){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *mensaje = obtener_un_string(payload,&offset);

    destruir_payload(payload);

    return true;
}


bool send_stdout(int socket, int pid, char*mensaje){

    t_paquete *paquete = crear_paquete(STDOUT);

    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, mensaje, strlen(mensaje) + 1);;

    return enviar_paquete(paquete,socket);

}


//---------------------STDIN------------------------

bool recv_stdin(int socket, int *pid,int *cant_bytes){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset=0;

    *pid = obtener_un_entero(payload,&offset);
    *cant_bytes = obtener_un_entero(payload, &offset);

    destruir_payload(payload);

    return true;
}


bool send_stdin(int socket, int pid, int cant_bytes){
    t_paquete * paquete = crear_paquete(STDIN);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&cant_bytes,sizeof(int));

    return enviar_paquete(paquete,socket);
}


bool recv_mensaje_stdin(int socket, int *pid,char **mensaje_enviar){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset=0;

    *pid = obtener_un_entero(payload,&offset);
    *mensaje_enviar = obtener_un_string(payload, &offset);

    destruir_payload(payload);

    return true;
}

bool send_mensaje_stdin(int socket, int pid, char* mensaje_enviar){
    t_paquete * paquete = crear_paquete(MENSAJE_STDIN);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,mensaje_enviar, strlen(mensaje_enviar) +1 );

    return enviar_paquete(paquete,socket);

}


//-------------FIN DE IO-------------
bool recv_fin_io(int socket, int *pid){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);


    destruir_payload(payload);

    return true;
}


bool send_fin_io(int socket, int pid){
    t_paquete *paquete = crear_paquete(FIN_IO);

    agregar_a_paquete(paquete,&pid,sizeof(int));

    return enviar_paquete(paquete,socket);
}

//----------------------Operaciones de contexto-----------------------------------
bool send_pedir_contexto(int socket, int pid){ //Manda el opcode y el PID
    t_paquete* paquete = crear_paquete(PEDIR_CONTEXTO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    return enviar_paquete(paquete, socket);
}

bool enviar_contexto_a_memoria(int socket, t_contexto* contexto){
    t_paquete* paquete = crear_paquete(ACTUALIZAR_CONTEXTO);

    //Empaquetacion del PID y el PC
    agregar_a_paquete(paquete, &(contexto->pid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(contexto->pc), sizeof(uint32_t));

    //Empaquetacion de registros de 1byte
    agregar_a_paquete(paquete, &(contexto->ax), sizeof(uint8_t));
    agregar_a_paquete(paquete, &(contexto->bx), sizeof(uint8_t));
    agregar_a_paquete(paquete, &(contexto->cx), sizeof(uint8_t));
    agregar_a_paquete(paquete, &(contexto->dx), sizeof(uint8_t));

    //Empaquetacion de registros de 4 bytes
    agregar_a_paquete(paquete, &(contexto->eax), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(contexto->ebx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(contexto->ecx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(contexto->edx), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(contexto->si), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(contexto->di), sizeof(uint32_t));

    //Empaquetacion de la TS
    int cant_segmentos = list_size(contexto->tabla_segmentos);
    agregar_a_paquete(paquete, &cant_segmentos, sizeof(int)); //Agrego la cantidad de segmentos que tiene

    for(int i=0; i<cant_segmentos;i++){ //Empaquetamos cada segmento uno por uno
        t_segmento* seg=list_get(contexto->tabla_segmentos,i);
        agregar_a_paquete(paquete, seg,sizeof(t_segmento));
    }

    return enviar_paquete(paquete, socket);
}

t_contexto* recibir_contexto(int socket){
    op_code cop = obtener_op_code(socket); // Consumimos el opcode

    void* payload = obtener_payload(socket);
    int offset = 0;
    int size;

    t_contexto* contexto = malloc(sizeof(t_contexto));
    contexto->tabla_segmentos = list_create();
    
    //Desempaquetacion de PID y PC
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->pid), payload + offset, sizeof(uint32_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->pc), payload + offset, sizeof(uint32_t)); 
    offset += size;

    //Desmpaquetacion de registros de 1byte
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->ax), payload + offset, sizeof(uint8_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->bx), payload + offset, sizeof(uint8_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->cx), payload + offset, sizeof(uint8_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->dx), payload + offset, sizeof(uint8_t)); 
    offset += size;

    //Desmpaquetacion de registros de 4 bytes
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->eax), payload + offset, sizeof(uint32_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->ebx), payload + offset, sizeof(uint32_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->ecx), payload + offset, sizeof(uint32_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->edx), payload + offset, sizeof(uint32_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->si), payload + offset, sizeof(uint32_t)); 
    offset += size;
    size = obtener_size(payload, &offset);
    memcpy(&(contexto->di), payload + offset, sizeof(uint32_t)); 
    offset += size;

    //Desempaquetacion y reconstruccion de la TS
    int cant_segmentos;
    size = obtener_size(payload, &offset);
    memcpy(&cant_segmentos, payload + offset, sizeof(int)); 
    offset += size;

    for(int i=0; i<cant_segmentos;i++){
        t_segmento* nuevo_segmento = malloc(sizeof(t_segmento));
        size = obtener_size(payload, &offset);
        memcpy(nuevo_segmento, payload + offset, sizeof(t_segmento)); offset += size;

        list_add(contexto->tabla_segmentos, nuevo_segmento);
    }

    destruir_payload(payload);
    return contexto;
}

bool send_pedir_instruccion(int socket, uint32_t pid, uint32_t pc){//Empaqueta el PID y el PC para mandarlos
    t_paquete* paquete = crear_paquete(FETCH_INSTRUCCION);

    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &pc, sizeof(uint32_t));

    return enviar_paquete(paquete, socket);
}

char* recibir_instruccion(int socket){ //Recibe el texto que representa la instruccion para enviarlo
    char* instruccion = NULL;

    op_code cop = obtener_op_code(socket);

    if(cop == MENSAJE){
        if(!recv_mensajeConexion(socket, &instruccion)){
            return NULL;
        }
    }

    return instruccion;
}

bool recv_dispatch(int socket, int *pid) { //Recibe el mensaje del scheduler para ordenarle a la CPU la ejecucion de un proceso
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false; //Control de errores
    
    int offset = 0;
    *pid = obtener_un_entero(payload, &offset);
    
    destruir_payload(payload);
    return true;
}
   
bool send_desalojo_por_interrupcion(int socket, uint32_t pid) { //Para comunicarle al scheduler el proceso desalojado
    t_paquete* paquete = crear_paquete(INTERRUPCION);
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    return enviar_paquete(paquete, socket);
}

bool send_exit_proceso(int socket, uint32_t pid){
    t_paquete* paquete = crear_paquete(PROCESS_EXIT);
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    return enviar_paquete(paquete,socket);
}