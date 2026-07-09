#include "../include/instrucciones.h"

//TODO : Compĺetar las instrucciones
bool procesar_instruccion(t_log* logger, char* operacion, char** instruccion_separada, t_contexto* contexto, int socket_km, int socket_ks){ //Se encarga de procesar la instruccion de acuerdo al operador recibido.
        if (strcmp(operacion, "NOOP") == 0) {
            // NOOP - Solo consume tiempo de CPU
            log_info(logger, "EXECUTE: Ejecutando NOOP");
        } 
        else if (strcmp(operacion, "SET") == 0) {
            // SET (Registro, Valor) - Asigna al registro el valor pasado como parámetro
            char* registro = instruccion_separada[1];
            u_int32_t valor = atoi(instruccion_separada[2]);

            log_info(logger, "EXECUTE: Ejecutando SET | Reg: %s | Valor: %u", registro, valor);
            escribir_registro(contexto,registro,valor);
        }
        else if (strcmp(operacion, "SUM") == 0) {
            // SUM (Registro Destino, Registro Origen) - Suma el RD y el RO, dejando el resultado en RD.
            char* registro_destino = instruccion_separada[1];
            char* registro_origen = instruccion_separada[2];

            u_int32_t valor_destino=leer_registro(contexto, registro_destino);
            u_int32_t valor_origen=leer_registro(contexto, registro_origen);

            escribir_registro(contexto,registro_destino,valor_destino+valor_origen);
            log_info(logger, "EXECUTE: SUM | %s ahora almacena el valor: %u", registro_destino, leer_registro(contexto,registro_destino));
        }
        else if (strcmp(operacion, "SUB") == 0) {
            // SUB (Registro Destino, Registro Origen) - Similar a SUM, pero restando al RD el RO
            char* registro_destino = instruccion_separada[1];
            char* registro_origen = instruccion_separada[2];

            u_int32_t valor_destino=leer_registro(contexto, registro_destino);
            u_int32_t valor_origen=leer_registro(contexto, registro_origen);

            escribir_registro(contexto,registro_destino,valor_destino - valor_origen);
            log_info(logger, "EXECUTE: SUB | %s ahora almacena el valor: %u", registro_destino, leer_registro(contexto,registro_destino));
        }
        else if (strcmp(operacion, "JNZ") == 0) {
            // JNZ (Registro, Instrucción) - Si el valor del registro es distinto de cero, actualiza el program counter al número de instrucción pasada por parámetro.
            char* registro = instruccion_separada[1];
            u_int32_t num_instruccion=atoi(instruccion_separada[2]);
            u_int32_t valor_registro=leer_registro(contexto, registro);

            if(valor_registro != 0){
                contexto->pc=num_instruccion;
                log_info(logger, "EXECUTE: JNZ | Registro %s es %u (!=0). PC salta a: %u", registro, valor_registro, num_instruccion);
            }else{
                log_info(logger, "EXECUTE: JNZ | Registro %s = 0. PC no realiza el salto.", registro);
            }
        }

        /* --- INSTRUCCIONES DE MEMORIA --- */
        else if (strcmp(operacion, "MOV_IN") == 0) {
            // MOV_IN (Registro Datos) - Lee el valor de memoria correspondiente a la Dir. Logica en el registro SI y lo almacena en Registro Datos
            char* registro_datos = instruccion_separada[1];
            uint32_t dir_logica = leer_registro(contexto, "SI");
            int bytes_a_leer = obtener_tam_registro(registro_datos);

            uint32_t valor_recibido = 0;
            if(mmu_leer(contexto->pid, dir_logica, bytes_a_leer, &valor_recibido, contexto, logger, socket_km)){
                escribir_registro(contexto, registro_datos, valor_recibido);
                log_info(logger, "EXECUTE: MOV_IN | Valor: %u -> Reg: %s", valor_recibido, registro_datos);
            } else {
                return manejar_seg_fault(logger, contexto, socket_ks);
            }
        }

        else if (strcmp(operacion, "MOV_OUT") == 0) {
            // MOV_OUT (Registro Datos) - Lee Registro Datos y lo escribe en la dir. fisica de memoria obtenida a partir de la Dir. Logica almacenada en DI
            char* registro_datos = instruccion_separada[1];
            uint32_t dir_logica = leer_registro(contexto, "DI");
            int bytes_a_escribir = obtener_tam_registro(registro_datos);

            uint32_t valor_a_enviar = leer_registro(contexto, registro_datos);

            if(mmu_escribir(contexto->pid, dir_logica, bytes_a_escribir, &valor_a_enviar, contexto, logger, socket_km)){
                log_info(logger, "EXECUTE: MOV OUT | Dir. Logica: %u -> Valor: %u", dir_logica, valor_a_enviar);
            } else {
                return manejar_seg_fault(logger, contexto, socket_ks);
            }
        }
       
        else if (strcmp(operacion, "COPY_MEM") == 0) {
            // COPY_MEM (Registro Tamaño) - Copia un bloque de datos desde SI hacia DI, frenando al alcanzar el valor de Registro Tamaño
            char* reg_tamanio = instruccion_separada[1];
            uint32_t tamanio = leer_registro(contexto, reg_tamanio);

            uint32_t dir_logica_origen = leer_registro(contexto, "SI");
            uint32_t dir_logica_destino= leer_registro(contexto, "DI");

            void* buffer_temporal = malloc(tamanio);

            if(mmu_leer(contexto->pid, dir_logica_origen, tamanio, buffer_temporal, contexto, logger, socket_km)){
                if(mmu_escribir(contexto->pid, dir_logica_destino, tamanio, buffer_temporal, contexto, logger, socket_km)){
                log_info(logger, "EXECUTE: COPY_MEM | Copiados %u bytes", tamanio);
                } else {
                    free(buffer_temporal);
                    return manejar_seg_fault(logger, contexto, socket_ks);
                }
                free(buffer_temporal);
            } else {
                free(buffer_temporal);
                return manejar_seg_fault(logger, contexto, socket_ks);
            }
        }

        /* --- SYSCALLS --- */
        else if (strcmp(operacion, "MUTEX_CREATE") == 0) {
            // MUTEX_CREATE (Nombre Mutex)
            char* nombre_mutex = instruccion_separada[1];
            send_mutex_create_cpu(socket_ks, contexto->pid, nombre_mutex);
            log_info(logger, "EXECUTE: Ejecutando MUTEX_CREATE | Mutex: %s", nombre_mutex);
            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "MUTEX_LOCK") == 0) {
            // MUTEX_LOCK (Nombre Mutex)
            char* nombre_mutex = instruccion_separada[1];
            send_mutex_lock_cpu(socket_ks, contexto->pid, nombre_mutex);
            log_info(logger, "EXECUTE: Ejecutando MUTEX_LOCK | Mutex: %s", nombre_mutex);
            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "MUTEX_UNLOCK") == 0) {
            // MUTEX_UNLOCK (Nombre Mutex)
            char* nombre_mutex = instruccion_separada[1];
            send_mutex_unlock_cpu(socket_ks, contexto->pid, nombre_mutex);
            log_info(logger, "EXECUTE: Ejecutando MUTEX_UNLOCK | Mutex: %s", nombre_mutex);
            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "MEM_ALLOC") == 0) {
            // MEM_ALLOC (Id del Segmento, Tamaño)
            int id_segmento = atoi(instruccion_separada[1]); 
            int tam = atoi(instruccion_separada[2]);
            log_info(logger, "EXECUTE: Ejecutando MEM_ALLOC | PID: %d, id_segmento: %d, Tamaño: %d", contexto->pid, id_segmento, tam);
            send_mem_alloc_cpu(socket_ks, contexto->pid, id_segmento, tam);

            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "MEM_FREE") == 0) {
            // MEM_FREE (Id del Segmento)
            int id_segmento = atoi(instruccion_separada[1]);

            log_info(logger, "EXECUTE: Ejecutando MEM_FREE | Id. Seg: %d", id_segmento);
            send_mem_free_cpu(socket_ks,contexto->pid, id_segmento);
        
            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "SLEEP") == 0) {
            // SLEEP (Tiempo) 
            int tiempo= atoi(instruccion_separada[1]);
           
            send_sleep_cpu(socket_ks, contexto->pid, tiempo);

            log_info(logger, "EXECUTE: Ejecutando SLEEP | Tiempo: %d", tiempo);
            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "STDOUT") == 0 || strcmp(operacion, "STDIN") == 0 ) {
            // STDOUT / STDIN (Registro Dirección Lógica, Registro Tamaño) 
            char* reg_direccion = instruccion_separada[1];
            char* reg_tamanio = instruccion_separada[2];
            
            uint32_t dir_logica = leer_registro(contexto, reg_direccion);
            uint32_t tam = leer_registro(contexto, reg_tamanio);

            //Traduccion
            uint32_t dir_fisica;
            if(!traducir_direccion(dir_logica, tam, contexto, logger, &dir_fisica)){
                return manejar_seg_fault(logger, contexto, socket_ks);
            }

            if(strcmp(operacion, "STDOUT") == 0){
                log_info(logger, "EXECUTE: Ejecutando STDOUT | Dir: %u | Tam: %u", dir_fisica, tam);
                send_stdin_o_stdout_cpu(socket_ks, STDOUT, contexto->pid, tam, dir_fisica);
            }else{
                log_info(logger, "EXECUTE: Ejecutando STDIN | Dir: %u | Tam: %u", dir_fisica, tam);
                send_stdin_o_stdout_cpu(socket_ks,STDIN, contexto->pid,tam, dir_fisica);
            }
            
            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "INIT_PROC") == 0) {
            // INIT_PROC (Archivo de instrucciones, Prioridad)
            char* archivo = instruccion_separada[1];
            int prioridad = atoi(instruccion_separada[2]);
            
   
            log_info(logger, "EXECUTE: Ejecutando INIT_PROC | Archivo: %s | Prioridad: %d", archivo, prioridad);
            send_new_process_cpu(socket_ks, contexto->pid ,archivo, prioridad);

            return finalizar_por_syscall(contexto, socket_km);
        }
        else if (strcmp(operacion, "EXIT") == 0) {
            // EXIT - Finaliza el proceso

            send_exit_cpu(socket_ks, contexto->pid); //Se avisa al ks que el proceso termino. Tiene que ser destruido.

            log_info(logger, "EXECUTE: Ejecutando EXIT para el PID: %d", contexto->pid);

            return false;
        }
        else {
            log_warning(logger, "Instruccion no reconocida: %s", operacion);
        }

    return true;
}

//Funcion aux. para obtener el puntero al registro segun su nombre
uint32_t leer_registro(t_contexto* contexto, char* nombre_registro){
    //Registros de 1 byte
    if(strcmp(nombre_registro,"AX")==0) return contexto->ax;
    else if(strcmp(nombre_registro,"BX")==0) return contexto->bx;
    else if(strcmp(nombre_registro,"CX")==0) return contexto->cx;
    else if(strcmp(nombre_registro,"DX")==0) return contexto->dx;
    
    //Registro de 4 bytes
    else if(strcmp(nombre_registro,"EAX")==0) return contexto->eax;
    else if(strcmp(nombre_registro,"EBX")==0) return contexto->ebx;
    else if(strcmp(nombre_registro,"ECX")==0) return contexto->ecx;
    else if(strcmp(nombre_registro,"EDX")==0) return contexto->edx;
    else if(strcmp(nombre_registro,"SI")==0) return contexto->si;
    else if(strcmp(nombre_registro,"DI")==0) return contexto->di;
    else if(strcmp(nombre_registro,"PC")==0) return contexto->pc;
    
    return 0;
}

void escribir_registro(t_contexto* contexto, char* nombre_registro, u_int32_t valor){//Funcion aux. para escribir un valor en un registro
    if(strcmp(nombre_registro,"AX")==0) contexto->ax = (uint8_t)valor;
    else if(strcmp(nombre_registro,"BX")==0) contexto->bx = (uint8_t)valor;
    else if(strcmp(nombre_registro,"CX")==0) contexto->cx = (uint8_t)valor;
    else if(strcmp(nombre_registro,"DX")==0) contexto->dx = (uint8_t)valor;
    else if(strcmp(nombre_registro,"EAX")==0) contexto->eax = valor;
    else if(strcmp(nombre_registro,"EBX")==0) contexto->ebx = valor;
    else if(strcmp(nombre_registro,"ECX")==0) contexto->ecx = valor;
    else if(strcmp(nombre_registro,"EDX")==0) contexto->edx = valor;
    else if(strcmp(nombre_registro,"SI")==0) contexto->si = valor;
    else if(strcmp(nombre_registro,"DI")==0) contexto->di = valor;
    else if(strcmp(nombre_registro,"PC")==0) contexto->pc = valor;
}

int obtener_tam_registro(char* nombre_registro){//Funcion aux. para obtener el tamaño del registro
    if (strlen(nombre_registro) == 2 && nombre_registro[1] == 'X') return 1; // AX, BX, CX, DX
    return 4; // EAX, SI, DI y demas.
}

//Funcion auxiliar que agrupa comportamiento comun para finalizar la ejecución de CPU por una syscalls
bool finalizar_por_syscall(t_contexto* contexto, int socket_km){
    contexto->pc++; //Para que cuando el proceso vuelva a ejecutarse, continue con la siguiente instruccion.
    send_contexto(socket_km, contexto);
    return false;
}

bool manejar_seg_fault(t_log* logger, t_contexto* contexto, int socket_ks){
    log_error(logger, "## PID: %u - Error: Segmentation Fault", contexto->pid);

    send_exit_segfault_cpu(socket_ks, contexto->pid);
    
    return false;
}