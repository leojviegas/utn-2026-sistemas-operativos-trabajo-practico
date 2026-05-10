#ifndef SERVER_ESCUCHA_H_
#define SERVER_ESCUCHA_H_

#include <utils/hello.h>
#include <commons/log.h>
#include <pthread.h>
#include "config_kernel_memory.h"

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
