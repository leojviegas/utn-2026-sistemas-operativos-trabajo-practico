#ifndef INICIAR_MODULOS
#define INICIAR_MODULOS

#include <semaphore.h>
#include <commons/collections/list.h>

extern t_list* cpus_libres;
extern sem_t sem_cpus_libres;

extern int socket_kernel_memory;
extern int socket_io_sleep;
extern int socket_io_stdin;
extern int socket_io_stdout;


void cpus_inicializar();


#endif