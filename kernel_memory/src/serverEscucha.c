#include "../include/serverEscucha.h"
#include "../include/feature/swap.h"
int socket_ks_push = -1; // esto de aca es pura y exclusivamente para poder enviar el BSOD al Kernel Scheduler cuando se desconecte un Memory Stick
extern char* scripts_basepath;

static void procesarConexion(t_log *logger, char* server_name, int socket_cliente){
    op_code cop;

    tipo_cliente tipo_cliente = NULL_CLIENTE;
    char* nombre_cliente = "Desconocido";
    int id_cliente = -1;


    while(socket_cliente != -1){

        cop = obtener_op_code(socket_cliente);
        if (cop == -1) {
            switch (tipo_cliente) {
                case CPU:
                    log_info(logger,"Se desconectó: %s con ID %d (Socket: %d)", nombre_cliente, id_cliente, socket_cliente);
                    break;
                case KERNEL_SCHEDULER:
                    log_info(logger,"Se desconectó cliente %s (Socket: %d)", nombre_cliente, socket_cliente);
                    if (socket_cliente == socket_ks_push) socket_ks_push = -1; 
                    break;
                case MEMORY_STICK:
                    log_info(logger,"Se desconectó: %s con ID %d (Socket: %d)", nombre_cliente, id_cliente, socket_cliente);
                    eliminar_memory_stick_de_lista(id_cliente); // Elimino el memory stick de la lista al desconectarse

                    if (socket_ks_push == -1) {
                        log_info(logger, "No se pudo enviar BSOD porque el Kernel Scheduler no está conectado.");
                        
                    } else {
                        send_blue_screen(socket_ks_push); //no se a que se refiere facu con 'valor_fin' en la firma de la funcion
                        log_info(logger, "BSOD enviado al Kernel Scheduler.");

                    }

                    break;
                case SWAP:
                    log_info(logger,"Se desconectó %s (Socket: %d)", nombre_cliente, socket_cliente);
                    break;
                default:
                    log_info(logger,"Se desconectó %s (Socket: %d)", nombre_cliente, socket_cliente);
                    break;
            }

            
            return;
        }


        //log_info(logger, "Codigo recibido: %d", cop);
            
        switch (cop)
        {
       case MENSAJE: {
            char* mensaje = NULL;

            if(!recv_mensajeConexion(socket_cliente, &mensaje)){
               
                log_error(logger,"Fallo al recibir mensaje de conexión");
            } else {
                log_info(logger,"Me llego este mensaje %s\n",mensaje);
            }

            if (mensaje != NULL) {
                free(mensaje);
            }
            break;
        }
        case HANDSHAKE_KS_REQ:{
            int dato;
            recv_mensaje_handshake(socket_cliente, &dato);
            tipo_cliente = KERNEL_SCHEDULER;
            nombre_cliente = "Kernel Scheduler (peticiones)";
            log_info(logger, "## Kernel Scheduler conectado - canal peticiones - Socket: %d", socket_cliente);
            break;
        }
        case HANDSHAKE_KS_PUSH:{
            int dato;
            recv_mensaje_handshake(socket_cliente, &dato);
            tipo_cliente = KERNEL_SCHEDULER;
            nombre_cliente = "Kernel Scheduler (notificaciones)";
            socket_ks_push = socket_cliente;
            log_info(logger, "## Kernel Scheduler conectado - canal notificaciones - Socket: %d", socket_cliente);
            break;

        }
        case HANDSHAKE_MEMORY_STICK:{            
            int tamanio;
            recv_mensaje_handshake(socket_cliente,&tamanio);
            log_info(logger, "## Memory Stick de %d bytes Conectada",tamanio);
            
            t_memory_stick* nuevo_memory_stick = crear_memory_stick(tamanio, socket_cliente);
            agregar_memory_stick_a_lista(nuevo_memory_stick);
            tipo_cliente = MEMORY_STICK;
            nombre_cliente = "Memory Stick";
            id_cliente = nuevo_memory_stick->id_stick;

            
            
            //TODO enviar a facu memoria actualizada
            if (socket_ks_push == -1)
            {
                log_info(logger, "No se pudo enviar memoria actualizada porque el Kernel Scheduler no está conectado.");
            }
            else
            {
                send_nueva_memoria_disponible(socket_ks_push, nuevo_memory_stick->tamanio, obtener_MEMORIA_REAL_TOTAL());
                log_info(logger, "Se envio memoria actualizada a Kernel Scheduler con la memoria nueva y la total");
            }

            break;
        }
        case HANDSHAKE_CPU:{
            
            int id_cpu;
            recv_mensaje_handshake(socket_cliente,&id_cpu);

            tipo_cliente = CPU;
            nombre_cliente = "CPU";
            id_cliente = id_cpu;

            log_info(logger,"## CPU %d Conectada",id_cpu);
            int tam_max_segmento = obtener_segment_max_size();
            send(socket_cliente, &tam_max_segmento, sizeof(int), 0);
            break;
        }
        case HANDSHAKE_SWAP:{
            int dato;
            recv_mensaje_handshake(socket_cliente,&dato);

            tipo_cliente = SWAP;
            nombre_cliente = "SWAP";

            log_info(logger,"## SWAP Conectada");
            break;
        }
        case INIT_PROC:{
            int pid;
            char* path;
            recv_init_proc(socket_cliente, &pid, &path);
            log_info(logger,"## PID: %d - Pedido de creación de proceso con path: %s", pid, path);
            t_proceso* nuevoProceso = crear_proceso(pid, path);
            if (nuevoProceso == NULL)
            {
                log_error(logger, "## PID: %d - Error al crear proceso", pid);
                int result = -1;
                send_proceso_creado(socket_cliente, PROC_CREADO_ERROR);
                // send(socket_cliente, &result, sizeof(int), 0); //ENVIO el resultado, 0 si exitoso, -1 si falló
            } else
            {
                log_info(logger, "## PID: %d - Proceso Creado", nuevoProceso->pid);
                int result = 0;
                send_proceso_creado(socket_cliente, PROC_CREADO_OK);
                // send(socket_cliente, &result, sizeof(int), 0); //ENVIO el resultado, 0 si exitoso, -1 si falló
                agregar_proceso_a_lista(nuevoProceso);
            }
            free(path);

            break;
        }
        case PEDIR_CONTEXTO:{
            void* payload = obtener_payload(socket_cliente);
            int offset = 0;
            uint32_t pid = obtener_un_entero(payload, &offset);
            destruir_payload(payload);
            
            log_info(logger, "## PID: %d - Pedido de contexto recibido", pid);
            
            t_proceso* proceso = obtener_proceso_por_pid(pid);
            if (proceso != NULL) {
                send_contexto(socket_cliente, &(proceso->contexto));
                log_info(logger, "## PID: %d - Contexto Enviado", pid);
            } else {
                log_error(logger, "## PID: %d - Proceso no encontrado al pedir contexto", pid);
            }
            break;
        }
        case FETCH_INSTRUCCION:{
            void* payload = obtener_payload(socket_cliente);
            int offset = 0;
            uint32_t pid = obtener_un_entero(payload, &offset);
            uint32_t pc = obtener_un_entero(payload, &offset);
            destruir_payload(payload);
            
            log_info(logger, "## PID: %d - Se recibio un pedido de Instruccion con el PC: %d", pid, pc);
            char* instruccion = obtener_siguiente_instruccion(pid, pc);
            log_info(logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s", pid, pc, instruccion);
            
            send_mensajeConexion(socket_cliente, instruccion);
            free(instruccion);
            break;
        }
        case CONTEXTO:{

            t_contexto* contexto_actualizado;
            recv_contexto(socket_cliente, &contexto_actualizado);
            

            log_info(logger, "## PID: %d - Actualizar Contexto Recibido (PC: %d)", contexto_actualizado->pid, contexto_actualizado->pc);
            
            t_proceso* proceso = obtener_proceso_por_pid(contexto_actualizado->pid);
            if (proceso != NULL) {
                // Liberar la tabla de segmentos vieja
                list_destroy_and_destroy_elements(proceso->contexto.tabla_segmentos, free);
                // Actualizar contexto
                proceso->contexto = *contexto_actualizado;
                
                log_info(logger, "## PID: %d - Contexto Actualizado. Registros: AX:%d, BX:%d, CX:%d, DX:%d, EAX:%d, EBX:%d, ECX:%d, EDX:%d, SI:%d, DI:%d, PC:%d", 
                         proceso->pid, proceso->contexto.ax, proceso->contexto.bx, proceso->contexto.cx, proceso->contexto.dx,
                         proceso->contexto.eax, proceso->contexto.ebx, proceso->contexto.ecx, proceso->contexto.edx,
                         proceso->contexto.si, proceso->contexto.di, proceso->contexto.pc);

                // Nota: no liberamos el contexto_actualizado->tabla_segmentos porque ahora es propiedad del proceso
                free(contexto_actualizado);
            } else {
                log_error(logger, "## PID: %d - Proceso no encontrado al actualizar contexto", contexto_actualizado->pid);
                list_destroy_and_destroy_elements(contexto_actualizado->tabla_segmentos, free);
                free(contexto_actualizado);
            }
            break;
        }
        case PROCESS_EXIT:{
            void* payload = obtener_payload(socket_cliente);
            int offset = 0;
            uint32_t pid = obtener_un_entero(payload, &offset);
            destruir_payload(payload);

            log_info(logger, "## PID: %d - Finalizando proceso", pid);
            eliminar_proceso_de_lista(pid);
            break;
        }
        case MEM_ALLOC: {

            int pid;
            uint32_t id_segmento;
            int tamanio_segmento;
            
            recv_allocar_memoria(socket_cliente, &pid, &id_segmento, &tamanio_segmento);

            log_info(logger, "## PID: %d - Pedido de Allocar Memoria - ID Segmento: %d, Tamaño Segmento: %d", pid, id_segmento, tamanio_segmento);
            
            int base_segmento = asignar_espacio_en_memoria(pid, id_segmento, tamanio_segmento);
            if (base_segmento == OUT_OF_MEMORY){
                send_out_of_memory(socket_cliente);
            }
            else if (base_segmento == SE_REQUIERE_DESALOJO_POR_COMPACTACION){
                log_info(logger, "## PID: %d - Compactacion necesaria: se realiza el pedido de desalojo por compactacion al kernel scheduler enviando -1", pid);
                send_segmento_alloqueado_en_memoria(socket_cliente, base_segmento);
            }
            else {
                log_info(logger, "## PID: %d - Se asigno memoria para el segmento DE ID %d de tamanio %d en la direccion fisica %d", pid, id_segmento, tamanio_segmento, base_segmento);
                send_segmento_alloqueado_en_memoria(socket_cliente, base_segmento);
            }
            break;
        }
        case DESALOJO_POR_COMPACTACION_FINALIZADO: {
            log_info(logger, "## Pedido de desalojo por compactacion finalizado recibido del Kernel Scheduler. Se realizará la asignación de memoria.");
            recv_compactacion_kernel_memory(socket_cliente);
            
            //TODO: logica de compactacion. poner en compactacion.c
            
            send_fin_compactacion_kernel_memory(socket_cliente);
            break;
        }
        case MEM_FREE: {

            int pid;
            uint32_t id_segmento;

            // Recibir PID e ID de segmento a liberar
            recv_liberar_espacio_en_memoria(socket_cliente, &pid, &id_segmento);
            log_info(logger, "## PID: %d - Pedido de Liberar Memoria - ID Segmento: %d", pid, id_segmento);

            int tamanio_liberado = liberar_espacio_de_la_memoria(pid, id_segmento);
            if(tamanio_liberado == -1){
                log_error(logger, "## PID: %d - Error al liberar segmento de memoria. Segmento no encontrado o ya liberado.", pid);
            }
            else {
                log_info(logger, "## PID: %d - Segmento de ID %d liberado correctamente. Tamaño liberado: %d bytes.", pid, id_segmento, tamanio_liberado);
                send_memoria_de_segmento_liberada(socket_cliente, tamanio_liberado);
            }
            break;
        }
        case PEDIDO_LECTURA_EN_MEMORIA:{

            int pid;
            int dir_fisica;
            int tamanio_a_leer;
            recv_pedir_dato_memoria(socket_cliente, &pid, &dir_fisica, &tamanio_a_leer);

            log_info(logger, "## PID: %d - Lectura - Dir. Física: %d, Tamaño a leer: %d", pid, dir_fisica, tamanio_a_leer);
            
            char* dato_memoria = leer_memoria_en_stick(dir_fisica, tamanio_a_leer);

            send_dato_memoria_encontrado(socket_cliente, dato_memoria);
            free(dato_memoria);
            break;
        }
        case RESPUESTA_LECTURA_EN_STICK: {

            //algun send
            /*
             La lógica planteada es correcta en su concepción, pero requiere de algunos ajustes técnicos. A continuación, el detalle de las observaciones sobre tus comentarios:                                          
                                                                                                                                                                                                               
  1. En  gestion_memoria.c :                                                                                                                                                                                   
  La estrategia de enviar la petición mediante una función  send  y luego bloquear la ejecución llamando a  sem_wait  es la manera adecuada de manejarlo. Sin embargo, debes contemplar lo siguiente:          
      • Antes de realizar el envío, necesitarás la lógica para determinar a qué estructura  t_memory_stick  corresponde la  dir_fisica . De ahí obtendrás el  socket_cliente  que requiere el  send .          
      • El nombre del semáforo declarado en la estructura es  semaforo_para_respuesta  en lugar de  sem_respuesta .
      • Una vez que el  sem_wait  se destrabe (después de que llegue la respuesta), la función  leer_memoria_en_stick  debería retornar el contenido guardado en  stick->ultimo_dato_leido .
  2. En  serverEscucha.c  (caso  RESPUESTA_LECTURA_EN_STICK ):
  El comentario  //algun send  no aplica en este caso. Puesto que estás procesando la respuesta proveniente de la Memory Stick, lo que corresponde aquí es llamar a una función de tipo recv para obtener el   
  payload  enviado a través del socket.
  Luego de recibir ese dato, es correcto asignarlo a  stick->ultimo_dato_leido  y ejecutar  sem_post(&stick->semaforo_para_respuesta) . Ese  sem_post  será el responsable de destrabar el hilo que quedó a la 
  espera en el punto 1.
  3. En  protocolos.c :
      • Las firmas de las funciones  send_...  y  recv_...  deben incluir el  int socket  como parámetro inicial para saber por qué canal comunicarse.
      • Ten en cuenta que vas a necesitar al menos dos pares de funciones en el protocolo para la lectura: un par  send/recv  para la petición (donde el Kernel Memory hace  send  y la Memory Stick hace  recv
      ) y otro par  send/recv  para la respuesta (donde la Memory Stick hace el  send  con el dato leído, y el Kernel Memory hace el  recv  dentro del switch de  serverEscucha.c ).
  

            */





            //stick->ultimo_dato_leido = payload;                                                                                                                                       
            //sem_post(&stick->sem_respuesta); 
            break;
        }
        case PEDIDO_ESCRITURA_EN_MEMORIA:{

            int pid;
            int dir_fisica;
            char* dato_a_guardar;
            recv_guardar_dato_memoria(socket_cliente, &pid, &dir_fisica, &dato_a_guardar);

            log_info(logger, "## PID: %d - Escritura - Dir. Física: %d, Dato a guardar: %s", pid, dir_fisica, dato_a_guardar);
            
            char* confirmacion = escribir_memoria_en_stick(dir_fisica, dato_a_guardar);
            send_mensajeConexion(socket_cliente, confirmacion);
            free(dato_a_guardar);
            free(confirmacion);
            break;
        }
        case RESPUESTA_ESCRITURA_EN_STICK: {










            break;
        }
        case DESUSPENDER_PROCESO: {
            int pid;
            recv_desuspender_proceso(socket_cliente, &pid);
            log_info(logger, "## PID: %d - Pedido de des-suspensión", pid);

            //Queda de TODO restaurar los segmentos del proceso desde SWAP a mem principal.
            //El resultado debera reflejar si los segmentos entraron (DESUSPENSION_OK) o si no habia espacio contiguo
            // (DESUSPENSION_SIN_ESPACIO) de momento mockeamos la rta en DESUSPENSION_OK
            int resultado = DESUSPENSION_OK;
            send_resultado_desuspension(socket_cliente, resultado);
            break;
        }
        case ESTRUCTURAS_LIBERADAS:
        {
            log_info(logger, "Pedido de liberación de estructuras (BSOD) recibido del Scheduler");

            // TODO: Acá hacés la lógica para liberar la memoria / procesos en KM si es necesario.
            t_list* procesos = obtener_todos_los_procesos();
            if (procesos != NULL) {
                while (!list_is_empty(procesos)) {
                    t_proceso* p = list_get(procesos, 0);
                    eliminar_proceso_de_lista(p->pid);
                }
            }

            // Confirmar al Scheduler que ya liberaste todo
            send_liberar_todas_las_estructuras(socket_cliente);
            break;
        }

        default:
            log_warning(logger, "Opcode no reconocido: %d. Consumiendo payload para intentar sincronizar.", cop);
            void* payload = obtener_payload(socket_cliente);
            if (payload != NULL) free(payload);
            break;
        }
    }
    return;
}



void* procesar_cliente(void* args){
    args_cliente *contexto = (args_cliente*) args;

    procesarConexion(contexto->logger, contexto->server_name, contexto->cliente_fd);

    close(contexto->cliente_fd);
    free(contexto);
    return NULL;
}

void* servidor_escucha(void* args){
    args_servidor *contexto = (args_servidor*) args;

    log_info(contexto->logger, "Servidor %s listo para recibir clientes", contexto->server_name);

    while(1){
        int cliente_fd = esperar_cliente(contexto->logger, contexto->server_name, contexto->socket_servidor);

        if (cliente_fd == -1) {
            break;
        }

        pthread_t tid_cliente;
        args_cliente *args_cli = malloc(sizeof(args_cliente));
        args_cli->logger = contexto->logger;
        args_cli->cliente_fd = cliente_fd;
        args_cli->server_name = contexto->server_name;

        if(pthread_create(&tid_cliente, NULL, procesar_cliente, args_cli) != 0){
            log_error(contexto->logger, "Error al crear thread para cliente");
            free(args_cli);
            close(cliente_fd);
        } else {
            pthread_detach(tid_cliente);
        }
    }

    return NULL;
}

