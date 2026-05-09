#include "../include/iniciar_modulos.h"

t_list* cpus_libres;
sem_t sem_cpus_libres;

int socket_kernel_memory;
int socket_io_sleep;
int socket_io_stdin;
int socket_io_stdout;


void cpus_inicializar(){
    cpus_libres = list_create();

    sem_init(&sem_cpus_libres,0,0);
}