#include "./limpieza.h"

void terminar_programa(t_log* logger, int* sockets, int cant_sockets){ //Funcion para limpiar memoria al cerrar los modulos
    if (logger != NULL) {
        log_destroy(logger);
    }

    if(sockets != NULL){//Recorremos el array de sockets para ir cerrandolos uno por uno
        for(int i=0; i<cant_sockets; i++){
                if (sockets[i] != -1) {
                liberar_conexion(sockets[i]);
            }
        }
    }
}