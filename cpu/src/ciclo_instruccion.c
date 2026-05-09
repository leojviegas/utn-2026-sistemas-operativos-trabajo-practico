#include "../include/ciclo_instruccion.h"
#include "../include/instrucciones.h"
#include <utils/protocolos.h> 
#include <sys/socket.h>

void iniciar_ciclo_instruccion(int socket_ks, int socket_km, t_log* logger, t_contexto* contexto_actual) {    
    bool seguir_ejecutando = true;

    while(seguir_ejecutando){        
        // --- FECTH --- //
        log_info(logger, "## PID: %u - FETCH: Program Counter: %u", contexto_actual->pid, contexto_actual->pc);

        //Pide y recibe la instruccion a ejecutar del KMemory
        send_pedir_instruccion(socket_km, contexto_actual->pid, contexto_actual->pc);
        char* instruccion_cruda = recibir_instruccion(socket_km);

        // Control de errores para evitar un SF si la memoria se desconecta/falla
        if (instruccion_cruda == NULL) {
            log_error(logger, "PID: %d - Error al recibir instruccion. Abortando", contexto_actual->pid);
            break;
        }

        // --- DECODE --- //
        char** instruccion_separada = string_split(instruccion_cruda, " "); //Separa la instruccion en partes
        char* operacion = instruccion_separada[0];

        log_info(logger, "## PID: %d - Ejecutando: %s", contexto_actual->pid, instruccion_cruda);
        
        // --- EXECUTE --- //
        uint32_t valor_pc_previo = contexto_actual->pc;
        seguir_ejecutando = procesar_instruccion(logger, operacion, instruccion_separada, contexto_actual, socket_km, socket_ks);

        // --- ACTUALIZACION --- //
        if(valor_pc_previo == contexto_actual->pc){ //Si no hubo un salto a causa de una instruccion
            contexto_actual->pc++; //Sigue el orden de ejecucion normal
        } 
        
        // --- LIMPIEZA --- //
        string_array_destroy(instruccion_separada);
        free(instruccion_cruda);

        // --- Cheackear Interrupciones --- //
        if(seguir_ejecutando){
            op_code codigo_interrupcion;

            int bytes_recibidos = recv(socket_ks, &codigo_interrupcion, sizeof(op_code), MSG_DONTWAIT); //Leemos el socket del scheduler SIN bloquear la ejecucion
            
            if (bytes_recibidos > 0 && codigo_interrupcion == INTERRUPCION) { //Si hay una interrupcion
                log_info(logger, "## Interrupción recibida");
                
                // Mismo flujo que la syscall: guardamos contexto y devolvemos PID
                enviar_contexto_a_memoria(socket_km, contexto_actual);
                send_desalojo_por_interrupcion(socket_ks, contexto_actual->pid);
                
                seguir_ejecutando = false; // Rompemos el bucle
            }
        }
    }
}