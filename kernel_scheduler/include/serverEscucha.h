#ifndef SERVER_ESCUCHA_H_
#define SERVER_ESCUCHA_H_

#include <utils/hello.h>
#include <utils/protocolos.h>
#include <commons/log.h>
#include <semaphore.h>

#include "pcb.h"
#include "colas_estado.h"
#include "iniciar_modulos.h"

typedef struct {
    t_log *logger;
    int socket_servidor;
    char *server_name;
} args_servidor;

typedef struct {
    t_log *logger;
    int cliente_fd;
    char *server_name;
} args_cliente;

void* servidor_escucha(void* args);

#endif
