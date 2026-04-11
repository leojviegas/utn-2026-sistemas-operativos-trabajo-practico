#include "./protocolos.h"

static void* serializar_MensajeConexion(int *size,char*mensaje){
   
    //calulo el tamaño del mensaje y le sumo un "+1" por el barra 0
    int size_mensaje = strlen(mensaje) + 1;

    //defino el tamaño de mi stream, que es el tamaño del opcode + mas int uno por el payload
    // y el otro por el tamaño que tiene mi mensaje + el tamaño de mi mensaje
    *size = sizeof(op_code) + sizeof(int) *2 + size_mensaje;

    //calculo el payload
    int size_payload = *size - sizeof(op_code) - sizeof(int);

    //defino el tamaño total de mi stream
    void *stream = malloc(*size);


    op_code codp = MENSAJE;

    // en la primera posicion del stream guardo el opcode
    memcpy(stream,&codp, sizeof(op_code));

    //en la segunda posicion guardo el size_payload
    memcpy(stream + sizeof(op_code), &size_payload, sizeof(int));

    //en la tercera guardo el tamaño de la cadenna de caracteres
    memcpy(stream + sizeof(op_code)+sizeof(int), &size_mensaje, sizeof(int));

    //en la cuarta guardo el mensae
    memcpy(stream + sizeof(op_code)+sizeof(int)*2, mensaje, size_mensaje);


    // stream = opCode | payload | tamañoMensaje | mensahe

    // stream = 00100 | 111101|  011010110 |  1010110
    return stream;
}



bool send_mensajeConexion(int socket_cliente, char* mensaje){
    
    //size va a ser el tamaño total del stream a enviar
    int size; 

    //serializo el mensaje a enviar
    void* stream = serializar_MensajeConexion(&size, mensaje);


    if(send(socket_cliente,stream,size,0) != size){
        free(stream);
        return false;
    }
    free(stream);
    return true;

}



static void* deserializar_mensajeConexion(void*stream, char** mensaje){
    int size_mensaje;
    //stream = tamaño mensaje | mensaje
    

    memcpy(&size_mensaje, stream, sizeof(int));

    char* cont_mensaje = malloc(size_mensaje);

    memcpy(cont_mensaje, stream + sizeof(int), size_mensaje);

    *mensaje = cont_mensaje;
}


bool recv_mensajeConexion(int socket_cliente, char**mensaje){
    
    int size_payload;

    //recivo el stream que equivale al tamaño del payload
    if(recv(socket_cliente,&size_payload,sizeof(int),0) != sizeof(int)){
        return false;
    }

    void *stream = malloc(size_payload);

    //recivo todo lo que esta despues del payload, el tamaño exacto indicado por el payload
    if(recv(socket_cliente,stream,size_payload,0)!= size_payload){
        free(stream);
        return false;
    }

    deserializar_mensajeConexion(stream,mensaje);

    free(stream);
    return true;

}

