#ifndef SERVER_ESCUCHA_H_
#define SERVER_ESCUCHA_H_

#include <utils/hello.h>
#include <commons/log.h>
#include <pthread.h>
#include "logger_memory_stick.h"

int server_escuchar(char* server_name,int socket_servidor);

#endif

