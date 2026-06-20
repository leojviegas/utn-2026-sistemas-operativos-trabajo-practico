#include "./protocolos.h"
#include "./contexto.h"
#include "./fragmento_stick.h"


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

uint32_t obtener_un_uint32(void* payload, int* offset){
    uint32_t valor;
    int size;

    size = obtener_size(payload, offset);

    memcpy(&valor, payload + *offset, size);
    *offset += size;
    return valor;
}

uint8_t obtener_un_uint8(void* payload, int* offset){
    uint8_t valor;
    int size;

    size = obtener_size(payload, offset);

    memcpy(&valor, payload + *offset, size);
    *offset += size;
    return valor;
}

t_segmento* obtener_un_segmento(void* payload, int* offset){
    t_segmento* segmento = malloc(sizeof(t_segmento));
    int size = obtener_size(payload, offset);
    memcpy(segmento, payload + *offset, size);
    *offset += size;
    return segmento;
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

bool send_mensaje_handshake_io(int socket, int handshake, char* dato_modulo){

    t_paquete *paquete = crear_paquete(handshake);

    agregar_a_paquete(paquete, dato_modulo, strlen(dato_modulo) + 1);
    return enviar_paquete(paquete,socket);

}

bool recv_mensaje_handshake_io(int socket, char **dato_modulo){
    
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *dato_modulo = obtener_un_string(payload,&offset);

    destruir_payload(payload);

    return true;
}


bool recv_mensajeConexion(int socket_cliente, char**mensaje){

    void *payload = obtener_payload(socket_cliente);
    if(payload == NULL) return false;

    int offset = 0;

    *mensaje = obtener_un_string(payload,&offset);

    destruir_payload(payload);

    return true;

}
/*
bool send_struct(int socket, prueba x){

    t_paquete *paquete = crear_paquete(STRUCT);

      agregar_a_paquete(paquete, &x.a, sizeof(int));
      agregar_a_paquete(paquete, x.b, strlen(x.b) + 1); 

    return enviar_paquete(paquete,socket);

}

bool recv_struct(int socket, prueba *x){
    
     void *payload = obtener_payload(socket);
       if(payload == NULL) return false;

        int offset = 0;

       // Obtenemos los datos (hace malloc adentro)
        x->a = obtener_un_entero(payload, &offset);
        x->b = obtener_un_string(payload, &offset);
   
       destruir_payload(payload);
   
       return true;


    return true;


}

*/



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

//----------------------Operaciones de contexto (sin-----------------------------------
bool send_pedir_contexto(int socket, int pid){ //Manda el opcode y el PID

    t_paquete* paquete = crear_paquete(PEDIR_CONTEXTO);
    agregar_a_paquete(paquete, &pid, sizeof(int));
    return enviar_paquete(paquete, socket);
}

bool send_contexto(int socket, t_contexto* contexto){
    t_paquete* paquete = crear_paquete(CONTEXTO);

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

bool recv_contexto(int socket, t_contexto** contexto_ptr){
    
    void* payload = obtener_payload(socket);
    if(payload == NULL) return false;
    int offset = 0;

    t_contexto* contexto = malloc(sizeof(t_contexto));
    inicializar_lista_segmentos(contexto);
    
    //Desempaquetacion de PID y PC
    contexto->pid = obtener_un_uint32(payload, &offset);
    contexto->pc = obtener_un_uint32(payload, &offset);

    //Desmpaquetacion de registros de 1byte
    contexto->ax = obtener_un_uint8(payload, &offset);
    contexto->bx = obtener_un_uint8(payload, &offset);
    contexto->cx = obtener_un_uint8(payload, &offset);
    contexto->dx = obtener_un_uint8(payload, &offset);

    //Desmpaquetacion de registros de 4 bytes
    contexto->eax = obtener_un_uint32(payload, &offset);
    contexto->ebx = obtener_un_uint32(payload, &offset);
    contexto->ecx = obtener_un_uint32(payload, &offset);
    contexto->edx = obtener_un_uint32(payload, &offset);
    contexto->si = obtener_un_uint32(payload, &offset);
    contexto->di = obtener_un_uint32(payload, &offset);

    //Desempaquetacion y reconstruccion de la TS
    int cant_segmentos = obtener_un_entero(payload, &offset);

    for(int i=0; i<cant_segmentos;i++){
        t_segmento* nuevo_segmento = obtener_un_segmento(payload, &offset);

        list_add(contexto->tabla_segmentos, nuevo_segmento);
    }

    destruir_payload(payload);
    *contexto_ptr = contexto;
    return true;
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
/*
bool recv_dispatch(int socket, int *pid) { //Recibe el mensaje del scheduler para ordenarle a la CPU la ejecucion de un proceso
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false; //Control de errores
    
    int offset = 0;
    *pid = obtener_un_entero(payload, &offset);
    
    destruir_payload(payload);
    return true;
}*/
   



bool recv_desalojo_prioridad(int socket, uint32_t *pid) {
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;
    *pid = obtener_un_entero(payload, &offset);

    destruir_payload(payload);
    return true;
}

bool send_desalojo_quantum(int socket, uint32_t pid){
    t_paquete* paquete = crear_paquete(INTERRUPCION);
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    return enviar_paquete(paquete, socket);
}

bool recv_desalojo_quantum(int socket, uint32_t* pid){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;
    *pid = obtener_un_entero(payload, &offset);

    destruir_payload(payload);

    return true;
}

bool send_desalojo_prioridad(int socket, uint32_t pid) {
    t_paquete* paquete = crear_paquete(DESALOJO_PRIORIDAD);
    agregar_a_paquete(paquete, &pid, sizeof(uint32_t));
    return enviar_paquete(paquete, socket);
}


/*--------------------------MENSAJE ENTRE KERNEL MEMORY Y LARGO PLAZO---------------*/
bool send_blue_screen(int socket){
    t_paquete *paquete = crear_paquete(BLUE_SCREEN);

    return enviar_paquete(paquete,socket);
}


bool recv_liberar_todas_las_estructuras(int socket){
    op_code codp = obtener_op_code(socket);

    if(codp != ESTRUCTURAS_LIBERADAS) return false;

    ///void *payload = obtener_payload(socket);
    //if(payload != NULL) destruir_payload(payload);

    return true;
}

bool send_liberar_todas_las_estructuras(int socket){
    t_paquete *paquete = crear_paquete(ESTRUCTURAS_LIBERADAS);
    //no agrega payload
    return enviar_paquete(paquete,socket);
}


/*---------------------------MENSAJES ENTRE CORTO PLAZO Y KERNEL MEMORY-------------*/


bool send_init_proc(int socket, int pid, char* path){

    t_paquete *paquete = crear_paquete(INIT_PROC);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,path,strlen(path) + 1);

    return enviar_paquete(paquete,socket);

}

bool recv_init_proc(int socket, int *pid, char**path){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset=0;

    *pid = obtener_un_entero(payload,&offset);
    *path = obtener_un_string(payload, &offset);

    destruir_payload(payload);

    return true;
}


bool recv_proceso_creado(int socket ,int *resultado_segmento){
    op_code codp = obtener_op_code(socket);

    if(codp != PROC_INIT) return false;

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset=0;

    *resultado_segmento = obtener_un_entero(payload,&offset);
    

    destruir_payload(payload);
    
    return true;
}


bool send_proceso_creado(int socket, int resultado_segmento){
    t_paquete *paquete = crear_paquete(PROC_INIT);

    agregar_a_paquete(paquete,&resultado_segmento,sizeof(int));


    return enviar_paquete(paquete,socket);
}


char *pedir_datos(int socket, int pid, int direccion_logica, int tamanio_a_leer){
    void* dato_memoria = NULL;
    int tamanio_recibido = 0;

    send_pedir_dato_memoria(socket, pid, direccion_logica, tamanio_a_leer);

    if (!recv_dato_memoria_encontrado(socket, &dato_memoria, &tamanio_recibido)) {
        return NULL;
    }

    char* datos_como_string = malloc(tamanio_recibido + 1);
    if (datos_como_string == NULL) {
        free(dato_memoria);
        return NULL;
    }

    memcpy(datos_como_string, dato_memoria, tamanio_recibido);
    datos_como_string[tamanio_recibido] = '\0';

    free(dato_memoria);
    return datos_como_string;
}

bool recv_pedir_dato_memoria(int socket, int *pid, int *dir_fisica, int *tamanio_a_leer){
    
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    
    *pid = obtener_un_entero(payload,&offset);
    *dir_fisica = obtener_un_entero(payload,&offset);
    *tamanio_a_leer = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;
}


bool send_pedir_dato_memoria(int socket, int pid, int dir_fisica, int tamanio_a_leer){

    t_paquete *paquete = crear_paquete(PEDIDO_LECTURA_EN_MEMORIA);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&dir_fisica,sizeof(int));
    agregar_a_paquete(paquete,&tamanio_a_leer,sizeof(int));


    return enviar_paquete(paquete,socket);
}


bool recv_dato_memoria_encontrado(int socket, void** dato_memoria, int* tamanio){

    op_code codp = obtener_op_code(socket);

    if(codp != ENVIO_DE_DATO) return false;


    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;
    *tamanio = obtener_size(payload, &offset);
    *dato_memoria = malloc(*tamanio);
    memcpy(*dato_memoria, payload + offset, *tamanio); 

    destruir_payload(payload);
    return true;

}

bool send_dato_memoria_encontrado(int socket, void* dato_memoria, int tamanio){

    t_paquete *paquete = crear_paquete(ENVIO_DE_DATO);

    agregar_a_paquete(paquete,dato_memoria, tamanio);

    return enviar_paquete(paquete,socket);

}

bool recv_guardar_dato_memoria(int socket,int *pid,int *dir_fisica,void **dato_memoria, int* tamanio){

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload, &offset);
    *dir_fisica = obtener_un_entero(payload, &offset);

    *tamanio = obtener_size(payload, &offset);
    *dato_memoria = malloc(*tamanio);
    memcpy(*dato_memoria, payload + offset, *tamanio);

    destruir_payload(payload);
    return true;
}


bool send_guardar_dato_memoria(int socket,int pid,int dir_fisica,void *dato_memoria, int tamanio){
    t_paquete *paquete = crear_paquete(PEDIDO_ESCRITURA_EN_MEMORIA);

    agregar_a_paquete(paquete, &pid, sizeof(int));
    agregar_a_paquete(paquete, &dir_fisica, sizeof(int));
    agregar_a_paquete(paquete,dato_memoria,tamanio);

    return enviar_paquete(paquete,socket);
}


bool recv_liberar_estructuras(int socket, int *pid){

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;

}


bool send_liberar_estructuras(int socket, int pid){

    t_paquete *paquete = crear_paquete(PROCESS_EXIT);

    agregar_a_paquete(paquete,&pid,sizeof(int));

    return enviar_paquete(paquete,socket);
}




int solicitar_memoria(int socket, int pid ,uint32_t id_segmento, int tamanio_segmento){

    int direccion_segmento;

    send_allocar_memoria(socket, pid, id_segmento, tamanio_segmento);

    recv_segmento_alloqueado_en_memoria(socket, &direccion_segmento);

    return direccion_segmento;    

}

bool send_allocar_memoria(int socket, int pid, uint32_t id_segmento, int tamanio_segmento){

    t_paquete *paquete = crear_paquete(MEM_ALLOC);


    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&id_segmento,sizeof(uint32_t));
    agregar_a_paquete(paquete,&tamanio_segmento,sizeof(int));


    return enviar_paquete(paquete,socket);    

}

bool recv_allocar_memoria(int socket, int* pid, uint32_t* id_segmento, int* tamanio_segmento){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    
    *pid = obtener_un_entero(payload,&offset);
    *id_segmento = obtener_un_uint32(payload,&offset);
    *tamanio_segmento = obtener_un_entero(payload,&offset);


    destruir_payload(payload);

    return true;

}


bool send_segmento_alloqueado_en_memoria(int socket, int direccion_segmento){

    t_paquete *paquete = crear_paquete(MEM_ALLOC_OK);

    agregar_a_paquete(paquete,&direccion_segmento,sizeof(int));


    return enviar_paquete(paquete,socket);    

}



bool recv_segmento_alloqueado_en_memoria(int socket, int* direccion_segmento){
    
    op_code codp = obtener_op_code(socket);
    if(codp != MEM_ALLOC_OK) return false;

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    
    *direccion_segmento = obtener_un_entero(payload,&offset);


    destruir_payload(payload);

    return true;

}


bool send_liberar_espacio_en_memoria(int socket,int pid,int id_segmento){
    
    t_paquete *paquete = crear_paquete(MEM_FREE);
    
    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&id_segmento,sizeof(int));
    
    
    return enviar_paquete(paquete,socket);    
}


bool recv_liberar_espacio_en_memoria(int socket,int *pid,int *id_segmento){


    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    
    *pid = obtener_un_entero(payload,&offset);
    *id_segmento = obtener_un_entero(payload,&offset);


    destruir_payload(payload);

    return true;
}

bool send_memoria_de_segmento_liberada(int socket, int tamanio_liberado){
    t_paquete *paquete = crear_paquete(MEM_FREE_OK);

    agregar_a_paquete(paquete, &tamanio_liberado, sizeof(int));

    return enviar_paquete(paquete,socket);    
}

bool recv_memoria_de_segmento_liberada(int socket, int* tamanio_liberado){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *tamanio_liberado = obtener_un_entero(payload, &offset);

    destruir_payload(payload);

    return true;
}

bool send_nueva_memoria_disponible(int socket, int memoria_nueva, int memoria_total)
{
    t_paquete *paquete = crear_paquete(NUEVA_MEMORIA_DISPONIBLE);

    agregar_a_paquete(paquete, &memoria_nueva, sizeof(int));
    agregar_a_paquete(paquete, &memoria_total, sizeof(int));

    return enviar_paquete(paquete,socket);    

}

bool recv_nueva_memoria_disponible(int socket, int *memoria_nueva, int *memoria_total) {

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    
    *memoria_nueva = obtener_un_entero(payload,&offset);
    *memoria_total = obtener_un_entero(payload,&offset);
    destruir_payload(payload);

    return true;

}






/*------------------------------MENSAJES ENTRE CORTO PLAZO Y CPU----------------*/
bool send_executar_proceso_en_cpu(int socket, int pid){
    
    t_paquete *paquete = crear_paquete(EXECUTE_PROC);


    agregar_a_paquete(paquete,&pid,sizeof(int));


    return enviar_paquete(paquete,socket);
}


bool recv_executar_proceso_en_cpu(int socket, int* pid){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    
    *pid = obtener_un_entero(payload,&offset);


    destruir_payload(payload);

    return true;

}


bool recv_sleep_cpu(int socket, int *pid ,int *tiempo_durmiendo){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *tiempo_durmiendo = obtener_un_entero(payload,&offset);


    destruir_payload(payload);

    return true;

}

bool send_sleep_cpu(int socket, int pid ,int tiempo_durmiendo){
        
    t_paquete *paquete = crear_paquete(SLEEP);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&tiempo_durmiendo,sizeof(int));
    

    return enviar_paquete(paquete,socket);
}


bool recv_stdin_o_stdout_cpu(int socket, int *pid ,int *tamanio_a_leer, int *direccion_fisica){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *tamanio_a_leer = obtener_un_entero(payload,&offset);
    *direccion_fisica = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;


}


bool send_stdin_o_stdout_cpu(int socket, op_code handshake ,int pid ,int tamanio_a_leer, int dirrecion_fisica){
    t_paquete *paquete = crear_paquete(handshake);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&tamanio_a_leer,sizeof(int));
    agregar_a_paquete(paquete,&dirrecion_fisica,sizeof(int));


    return enviar_paquete(paquete,socket);
}


bool recv_exit_cpu(int socket, int *pid){

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;

    
}

bool send_exit_cpu(int socket, int pid){
    
    t_paquete *paquete = crear_paquete(PROCESS_EXIT);

    agregar_a_paquete(paquete,&pid,sizeof(int));

    return enviar_paquete(paquete,socket);
}

bool recv_mutex_cpu(int socket, int *pid, char **nombre_mutex){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *nombre_mutex = obtener_un_string(payload,&offset);

    destruir_payload(payload);

    return true;
}

bool send_mutex_cpu(int socket, int pid, char *nombre_mutex, op_code handshake){
        
    t_paquete *paquete = crear_paquete(handshake);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,nombre_mutex,strlen(nombre_mutex)+1);

    return enviar_paquete(paquete,socket);
}

bool recv_mutex_create_cpu(int socket, int *pid, char **nombre_mutex){
    return recv_mutex_cpu(socket, pid, nombre_mutex);
}


bool send_mutex_create_cpu(int socket, int pid, char *nombre_mutex){
    return send_mutex_cpu(socket, pid, nombre_mutex, MUTEX_CREATE);
}


bool recv_mutex_lock_cpu(int socket, int *pid, char **nombre_mutex){
    return recv_mutex_cpu(socket, pid, nombre_mutex);
}

bool send_mutex_lock_cpu(int socket, int pid, char *nombre_mutex){
    return send_mutex_cpu(socket, pid, nombre_mutex, MUTEX_LOCK);
}


bool recv_mutex_unlock_cpu(int socket, int *pid, char **nombre_mutex){
    return recv_mutex_cpu(socket, pid, nombre_mutex);
}

bool send_mutex_unlock_cpu(int socket, int pid, char *nombre_mutex){
    return send_mutex_cpu(socket, pid, nombre_mutex, MUTEX_UNLOCK);
}


bool recv_new_process_cpu(int socket, int *pid ,char** path, int *prioridad){

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *path = obtener_un_string(payload,&offset);
    *prioridad = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;

}


bool send_new_process_cpu(int socket, int pid ,char *path, int prioridad){
    
    t_paquete *paquete = crear_paquete(INIT_PROC);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,path,strlen(path)+1);
    agregar_a_paquete(paquete,&prioridad,sizeof(int));
    

    return enviar_paquete(paquete,socket);
}


bool recv_mem_alloc_cpu(int socket,int* pid, uint32_t* id_segmento, int* tamanio_segmento){
    
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *id_segmento = obtener_un_uint32(payload, &offset);
    *tamanio_segmento = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;
}

bool send_mem_alloc_cpu(int socket, int pid, uint32_t id_segmento, int tamanio_segmento){
    
    t_paquete *paquete = crear_paquete(MEM_ALLOC);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&id_segmento,sizeof(uint32_t));
    agregar_a_paquete(paquete,&tamanio_segmento,sizeof(int));
    

    return enviar_paquete(paquete,socket);
}


bool send_mem_alloqueada_cpu(int socket, int pid,int direccion_fisica_nuevo_segmento){

    t_paquete *paquete = crear_paquete(MEM_ALLOC_OK);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&direccion_fisica_nuevo_segmento,sizeof(int));
    

    return enviar_paquete(paquete,socket);

}

bool recv_mem_alloqueada_cpu(int socket,int *pid,int *direccion_fisica_nuevo_segmento){
    
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *direccion_fisica_nuevo_segmento = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;
}



bool send_mem_free_cpu(int socket,int pid,int id_segmento){

    t_paquete *paquete = crear_paquete(MEM_FREE);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    agregar_a_paquete(paquete,&id_segmento,sizeof(int));
    

    return enviar_paquete(paquete,socket);
}


bool recv_mem_free_cpu(int socket,int *pid,int *id_segmento){

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    *id_segmento = obtener_un_entero(payload,&offset);

    destruir_payload(payload);

    return true;
}

bool send_compactacion_kernel_memory(int socket){
    t_paquete *paquete = crear_paquete(DESALOJO_POR_COMPACTACION_FINALIZADO);    
    //no agrega payload
    return enviar_paquete(paquete,socket);

}

bool recv_compactacion_kernel_memory(int socket){
    
    void *payload = obtener_payload(socket);
    if(payload != NULL) destruir_payload(payload);
    
    return true;
}

bool send_fin_compactacion_kernel_memory(int socket){
    t_paquete *paquete = crear_paquete(COMPACTACION_FINALIZADA);    
    //no agrega payload
    return enviar_paquete(paquete,socket);

}

bool recv_fin_compactacion_kernel_memory(int socket){
    op_code codp = obtener_op_code(socket);

    if(codp != COMPACTACION_FINALIZADA) return false;

    void *payload = obtener_payload(socket);
    if(payload != NULL) destruir_payload(payload);
    
    return true;
}

bool send_out_of_memory(int socket){
    t_paquete *paquete = crear_paquete(OUT_OF_MEMORY);
    return enviar_paquete(paquete,socket);
}


bool send_desalojo_cpu(int socket, int pid){
    t_paquete *paquete = crear_paquete(DESALOJO);    

    agregar_a_paquete(paquete,&pid,sizeof(int));

    return enviar_paquete(paquete,socket);
}

bool recv_desalojo_cpu(int socket, int *pid){

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;
    
    *pid = obtener_un_entero(payload,&offset);

    destruir_payload(payload);
    
    return true;
}

/*--------------------------------------MENSAJES ENTRE MEDIO PLAZO Y KERNEL MEMORY-----------------------------------*/
bool send_desuspender_proceso(int socket, int pid){

    t_paquete *paquete = crear_paquete(DESUSPENDER_PROCESO);

    agregar_a_paquete(paquete,&pid,sizeof(int));
    

    return enviar_paquete(paquete,socket);
}

bool recv_desuspender_proceso(int socket, int *pid){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    
    destruir_payload(payload);

    return true;
}

bool send_resultado_desuspension(int socket, int resultado){
    t_paquete *paquete = crear_paquete(DESUSPENDER_PROCESO);

    agregar_a_paquete(paquete,&resultado,sizeof(int));
    

    return enviar_paquete(paquete,socket);
}

bool recv_resultado_desuspension(int socket, int *resultado){
    op_code codp = obtener_op_code(socket);

    if(codp != DESUSPENDER_PROCESO) return false;

    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *resultado = obtener_un_entero(payload,&offset);
    
    destruir_payload(payload);
    return true;
// mensajes entre el kernel memory y swap
}
bool send_escribir_bloque_swap(int socket, int nro_bloque, void* contenido, int block_size) {
    t_paquete* paquete = crear_paquete(ESCRIBIR_BLOQUE_SWAP);
    agregar_a_paquete(paquete, &nro_bloque, sizeof(int));
    agregar_a_paquete(paquete, contenido, block_size);
    bool res = enviar_paquete(paquete, socket);
    return res;
}

bool recv_escribir_bloque_swap(int socket, int* nro_bloque, void** contenido){
    void* payload = obtener_payload(socket);
    if(!payload) return false;
    int offset = 0;
    *nro_bloque = obtener_un_entero(payload, &offset);
    *contenido = obtener_un_void(payload, &offset);
    destruir_payload(payload);
    return true;
}

bool send_leer_bloque_swap(int socket, int nro_bloque){
    t_paquete* paquete = crear_paquete(LEER_BLOQUE_SWAP);
    agregar_a_paquete(paquete, &nro_bloque, sizeof(int));
    bool res = enviar_paquete(paquete, socket);
    return res;
}

bool recv_leer_bloque_swap(int socket, int* nro_bloque){
    void* payload = obtener_payload(socket);
    if(!payload) return false;
    int offset = 0;
    *nro_bloque = obtener_un_entero(payload, &offset);
    destruir_payload(payload);
    return true;
}

bool send_bloque_swap_leido(int socket, void* contenido, int block_size){
    t_paquete* paquete = crear_paquete(BLOQUE_SWAP_LEIDO);
    agregar_a_paquete(paquete, contenido, block_size);
    bool res = enviar_paquete(paquete, socket);
    return res;
}

bool recv_bloque_swap_leido(int socket, void** contenido){
    void* payload = obtener_payload(socket);
    if(!payload) return false;
    int offset = 0;
    *contenido = obtener_un_void(payload, &offset);
    destruir_payload(payload);
    return true;
}

bool send_escritura_swap_ok(int socket){
    t_paquete* paquete = crear_paquete(ESCRITURA_SWAP_OK);
    return enviar_paquete(paquete, socket);
}

bool recv_escritura_swap_ok(int socket){
    op_code codp = obtener_op_code(socket);

    if(codp != ESCRITURA_SWAP_OK){
        return false;
    }

    return true;
}

// ---------------- Mensajes entre CPU y Memory Stick ----------------

bool send_lectura_ms(int socket, uint32_t offset, uint32_t tam){
    t_paquete* paquete = crear_paquete(LECTURA_MS);
    agregar_a_paquete(paquete, &offset, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tam, sizeof(uint32_t));
    
    return enviar_paquete(paquete, socket);
}

bool recv_dato_ms(int socket, void* destino, uint32_t tam){
    op_code cod = obtener_op_code(socket);
    if(cod != DATOS_MS) return false;

    void* payload = obtener_payload(socket);
    if(!payload) return false;
    
    int offset_payload = 0;
    int size = obtener_size(payload, &offset_payload);
    memcpy(destino, payload + offset_payload, size < tam ? size : tam);
    
    destruir_payload(payload);
    return true;
}

bool send_escritura_ms(int socket, uint32_t offset, uint32_t tam, void* datos){
    t_paquete* paquete = crear_paquete(ESCRITURA_MS);
    agregar_a_paquete(paquete, &offset, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tam, sizeof(uint32_t));
    agregar_a_paquete(paquete, datos, tam);
    return enviar_paquete(paquete,socket);
}

bool recv_ok_ms(int socket) {
    op_code confirmacion = obtener_op_code(socket);
    return (confirmacion == OK_MS);
}

bool recv_nuevo_memstick(int socket, char** ip, char** puerto, uint32_t* base, uint32_t* limite) {
    void* payload = obtener_payload(socket);
    if (payload == NULL) return false;

    int offset = 0;
    *ip = obtener_un_string(payload, &offset);
    *puerto = obtener_un_string(payload, &offset);
    *base = obtener_un_uint32(payload, &offset);
    *limite = obtener_un_uint32(payload, &offset);

    destruir_payload(payload);
    return true;
}

bool send_suspender_proceso(int socket, int pid){
    t_paquete *paquete = crear_paquete(SUSPENDER_PROCESO);
    agregar_a_paquete(paquete,&pid,sizeof(int));
    return enviar_paquete(paquete,socket);
}

bool recv_suspender_proceso(int socket, int *pid){
    void *payload = obtener_payload(socket);
    if(payload == NULL) return false;
    int offset = 0;

    *pid = obtener_un_entero(payload,&offset);
    destruir_payload(payload);
    return true;
}

//km pide bytes
bool send_mem_stick_read(int socket, int offset_local, int tam){
    t_paquete* paquete = crear_paquete(MEM_STICK_READ);

    agregar_a_paquete(paquete, &offset_local, sizeof(int));
    agregar_a_paquete(paquete, &tam, sizeof(int));

    return enviar_paquete(paquete,socket);
}

//ms recibe el pedido
bool recv_mem_stick_read(int socket, int* offset_local, int* tam){
    void* payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;
    *offset_local = obtener_un_entero(payload, &offset);
    *tam = obtener_un_entero(payload, &offset);

    destruir_payload(payload);

    return true;
}

//ms devuelve bytes que le pidieron
bool send_mem_stick_read_ok(int socket, void* content, int tam){
    t_paquete* paquete = crear_paquete(MEM_STICK_READ_OK);

    agregar_a_paquete(paquete,content,tam);

    return enviar_paquete(paquete, socket);
}

//km recibe los bytes que pidio
bool recv_mem_stick_read_ok(int socket, void** content, int* tam){
    op_code codp = obtener_op_code(socket);
    if(codp != MEM_STICK_READ_OK) return false;

    void* payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *tam = obtener_size(payload, &offset);
    *content = malloc(*tam);
    memcpy(*content, payload + offset, *tam);
    offset += *tam;
    
    destruir_payload(payload);

    return true;
}

//km manda bytes a guardar
bool send_mem_stick_write(int socket, int offset_local, void* content, int tam){
    t_paquete* paquete = crear_paquete(MEM_STICK_WRITE);

    agregar_a_paquete(paquete, &offset_local, sizeof(int));
    agregar_a_paquete(paquete, content, tam);

    return enviar_paquete(paquete, socket);
}

//ms recibe bytes para guardar
bool recv_mem_stick_write(int socket, int* offset_local, void** content, int* tam){
    void* payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;

    *offset_local = obtener_un_entero(payload, &offset);

    *tam = obtener_size(payload, &offset);
    *content = malloc(*tam);
    memcpy(*content, payload + offset, *tam);
    offset += *tam;
    
    destruir_payload(payload);

    return true;
}

//ms confirma que escribio
bool send_mem_stick_write_ok(int socket){
    t_paquete* paquete = crear_paquete(MEM_STICK_WRITE_OK);

    return enviar_paquete(paquete, socket);
}

//km recibe la confirmacion que ms escribio
bool recv_mem_stick_write_ok(int socket){
    op_code codp = obtener_op_code(socket);

    if(codp != MEM_STICK_WRITE_OK) return false;

    void* payload = obtener_payload(socket);

    if(payload != NULL) destruir_payload(payload);

    return true;
}

//ms avisa error que tuvo
bool send_mem_stick_err(int socket, t_mem_stick_error error_code){
    t_paquete* paquete = crear_paquete(MEM_STICK_ERR);

    agregar_a_paquete(paquete, &error_code, sizeof(t_mem_stick_error));

    return enviar_paquete(paquete, socket);
}

//km recibe el error que tuvo el ms
bool recv_mem_stick_err(int socket, t_mem_stick_error* error_code){
    op_code codp = obtener_op_code(socket);

    if(codp != MEM_STICK_ERR) return false;

    void* payload = obtener_payload(socket);
    if(payload == NULL) return false;

    int offset = 0;
    *error_code = obtener_un_entero(payload, &offset);

    destruir_payload(payload);
}

/*---------- Handshake extendido Memory Stick -> KM ----------*/

bool send_handshake_memory_stick(int socket, int tamanio, char* ip, char* puerto) {
    t_paquete* paquete = crear_paquete(HANDSHAKE_MEMORY_STICK_REQ);
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    agregar_a_paquete(paquete, ip, strlen(ip) + 1);
    agregar_a_paquete(paquete, puerto, strlen(puerto) + 1);
    return enviar_paquete(paquete, socket);
}

bool recv_handshake_memory_stick(int socket, int* tamanio, char** ip, char** puerto) {
    void* payload = obtener_payload(socket);
    if (payload == NULL) return false;

    int offset = 0;
    *tamanio = obtener_un_entero(payload, &offset);
    *ip      = obtener_un_string(payload, &offset);
    *puerto  = obtener_un_string(payload, &offset);

    destruir_payload(payload);
    return true;
}

/*---------- CPU pide resolucion de direccion fisica a KM ----------*/

bool send_resolver_direccion_fisica(int socket, uint32_t dir_fisica, int tamanio) {
    t_paquete* paquete = crear_paquete(RESOLVER_DIRECCION_FISICA);
    agregar_a_paquete(paquete, &dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamanio, sizeof(int));
    return enviar_paquete(paquete, socket);
}

bool recv_resolver_direccion_fisica(int socket, uint32_t* dir_fisica, int* tamanio) {
    void* payload = obtener_payload(socket);
    if (payload == NULL) return false;

    int offset = 0;
    *dir_fisica = obtener_un_uint32(payload, &offset);
    *tamanio    = obtener_un_entero(payload, &offset);

    destruir_payload(payload);
    return true;
}

/*---------- KM responde con la lista de fragmentos ----------*/

bool send_fragmentos_direccion_fisica(int socket, t_list* fragmentos) {
    t_paquete* paquete = crear_paquete(FRAGMENTOS_DIRECCION_FISICA);

    int cantidad = list_size(fragmentos);
    agregar_a_paquete(paquete, &cantidad, sizeof(int));

    for (int i = 0; i < cantidad; i++) {
        t_fragmento_stick* f = list_get(fragmentos, i);
        agregar_a_paquete(paquete, &f->id_stick,     sizeof(int));
        agregar_a_paquete(paquete, f->ip,             strlen(f->ip) + 1);
        agregar_a_paquete(paquete, f->puerto,         strlen(f->puerto) + 1);
        agregar_a_paquete(paquete, &f->offset_local,  sizeof(int));
        agregar_a_paquete(paquete, &f->bytes,         sizeof(int));
    }

    return enviar_paquete(paquete, socket);
}

t_list* recv_fragmentos_direccion_fisica(int socket) {
    op_code cod = obtener_op_code(socket);
    if (cod != FRAGMENTOS_DIRECCION_FISICA) return NULL;

    void* payload = obtener_payload(socket);
    if (payload == NULL) return NULL;

    int offset = 0;
    int cantidad = obtener_un_entero(payload, &offset);

    t_list* lista = list_create();

    for (int i = 0; i < cantidad; i++) {
        int   id_stick     = obtener_un_entero(payload, &offset);
        char* ip           = obtener_un_string(payload, &offset);
        char* puerto       = obtener_un_string(payload, &offset);
        int   offset_local = obtener_un_entero(payload, &offset);
        int   bytes        = obtener_un_entero(payload, &offset);

        t_fragmento_stick* f = crear_fragmento_stick(id_stick, ip, puerto, offset_local, bytes);
        free(ip);
        free(puerto);
        list_add(lista, f);
    }

    destruir_payload(payload);
    return lista;

    return true;
}