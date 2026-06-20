#ifndef MAIN_H_
#define MAIN_H_

#include <utils/hello.h>
#include <utils/sockets.h>

#include "config_cpu.h"
#include "ciclo_instruccion.h"
#include "mmu.h"

#include <pthread.h>
#include <commons/collections/list.h>

extern t_list* lista_memory_sticks;
extern pthread_mutex_t mutex_lista_sticks;

void* monitorear_sticks(void* arg);

#endif