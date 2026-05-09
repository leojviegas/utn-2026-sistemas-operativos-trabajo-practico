#include "../include/manejarIos.h"
#include <string.h>
#include <commons/log.h>
#include <unistd.h>

/*
void manejar_ios(int socket_scheduler,char*tipo_io ,t_log *logger){

    op_code cop;
    
    recv(socket_scheduler, &cop, sizeof(op_code),0);

    switch (cop)
    {
    case SLEEP:
        int pid;
        int tiempo_de_espera;

        log_info(logger,"hola desde sleep");

        //         stream = pid | tiempo de espera
        recv_sleep(socket_scheduler,&pid,&tiempo_de_espera);

        log_info(logger, "## PID: %d - Inicio de IO", pid);
        log_info(logger,"## PID: %d - Haciendo sleep por %d milisegundos.",pid,tiempo_de_espera);

        usleep(1000*tiempo_de_espera);

        log_info(logger, "## PID: %d - Fin de IO", pid);
        send_fin_io(socket_scheduler,pid);
        break;
    
    case STDOUT:
        char* mensaje;
        int pid;

        recv_stdout(socket_scheduler,&pid,&mensaje);
        
        log_info(logger, "## PID: %d - Inicio de IO", pid);
        log_info(logger,"## PID: %d - %s",pid,mensaje);

        log_info(logger, "## PID: %d - Fin de IO", pid);
        send_fin_io(socket_scheduler,pid);

        free(mensaje);
        break;

    case STDIN:
        int pid;
        int cant_bytes;

        recv_stdin(socket_scheduler,&pid,&cant_bytes);

        log_info(logger, "## PID: %d - Inicio de IO", pid);
        log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cant_bytes);
        
        char* mensaje = readline("> ");

        int tamanio_mensaje = strlen(mensaje);

        char* mensaje_enviar = malloc(cant_bytes + 1);

        if(tamanio_mensaje >= cant_bytes){
            strncpy(mensaje_enviar, mensaje, cant_bytes);
            mensaje_enviar[cant_bytes] = '\0';
        }else{
            strcpy(mensaje_enviar, mensaje);
            memset(mensaje_enviar + tamanio_mensaje, '\0', cant_bytes - tamanio_mensaje);
            mensaje_enviar[cant_bytes] = '\0';
        }

        send_mensaje_stdin(socket_scheduler, pid, mensaje_enviar);
        log_info(logger, "## PID: %d - Fin de IO", pid);

        send_fin_io(socket_scheduler, pid);
        free(mensaje);
        free(mensaje_enviar);

        break;
    default:
        break;
    }

}

*/

void manejar_ios(int socket_scheduler,char*tipo_io ,t_log *logger){

    op_code codp;
    

    while(1)
    {
    //TODO: SEMAFORO PARA IO

    if(recv(socket_scheduler, &codp, sizeof(op_code), 0) != sizeof(op_code)){
            log_warning(logger, "No se pudo conectar a kernel memory" );
            return;
        }

    if(strcmp(tipo_io, "SLEEP")==0 && codp == SLEEP){
        
        int pid;
        int tiempo_de_espera;

        log_info(logger,"hola desde sleep");

        //         stream = pid | tiempo de espera
        recv_sleep(socket_scheduler,&pid,&tiempo_de_espera);

        log_info(logger, "## PID: %d - Inicio de IO", pid);
        log_info(logger,"## PID: %d - Haciendo sleep por %d milisegundos.",pid,tiempo_de_espera);

        usleep(1000*tiempo_de_espera);

        log_info(logger, "## PID: %d - Fin de IO", pid);
        send_fin_io(socket_scheduler,pid);
    }
    else if(strcmp(tipo_io,"STDOUT") == 0 && codp == STDOUT){
            
        char* mensaje;
        int pid;

        recv_stdout(socket_scheduler,&pid,&mensaje);
        
        log_info(logger, "## PID: %d - Inicio de IO", pid);
        log_info(logger,"## PID: %d - %s",pid,mensaje);

        log_info(logger, "## PID: %d - Fin de IO", pid);
        send_fin_io(socket_scheduler,pid);

        free(mensaje);
    }
    else if(strcmp(tipo_io, "STDIN") == 0 && codp == STDIN){
        
        
        int pid;
        int cant_bytes;

       recv_stdin(socket_scheduler,&pid,&cant_bytes);

        log_info(logger, "## PID: %d - Inicio de IO", pid);
        log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cant_bytes);
        
        char* mensaje = readline("> ");

        int tamanio_mensaje = strlen(mensaje);

        char* mensaje_enviar = malloc(cant_bytes + 1);

        if(tamanio_mensaje >= cant_bytes){
            strncpy(mensaje_enviar, mensaje, cant_bytes);
            mensaje_enviar[cant_bytes] = '\0';
        }else{
            strcpy(mensaje_enviar, mensaje);
            memset(mensaje_enviar + tamanio_mensaje, '\0', cant_bytes - tamanio_mensaje);
            mensaje_enviar[cant_bytes] = '\0';
        }

        send_mensaje_stdin(socket_scheduler, pid, mensaje_enviar);
 
        log_info(logger, "## PID: %d - Fin de IO", pid);

        send_fin_io(socket_scheduler, pid);

    
        free(mensaje);
        free(mensaje_enviar);

    }
    else{
        log_error(logger,"Tipo de io no reconocida");
        break;
    }
    }

}