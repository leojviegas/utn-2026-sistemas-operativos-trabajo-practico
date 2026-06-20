#include "../include/serverEscucha.h"
#include "../include/feature/swap.h"
#include <poll.h>
#include <errno.h>
#include <unistd.h>
int socket_ks_push = -1; // esto de aca es pura y exclusivamente para poder enviar el BSOD al Kernel Scheduler cuando se desconecte un Memory Stick
extern char* scripts_basepath;

static bool procesarConexion(t_log *logger, char* server_name, int socket_cliente){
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

            
            return false;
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
        case HANDSHAKE_MEMORY_STICK_REQ:{
            int tamanio;
            char* ip_ms = NULL;
            char* puerto_ms = NULL;
            recv_handshake_memory_stick(socket_cliente, &tamanio, &ip_ms, &puerto_ms);
            log_info(logger, "## Memory Stick de %d bytes Conectada (Canal Peticiones)", tamanio);

            t_memory_stick* nuevo_memory_stick = crear_memory_stick(tamanio, socket_cliente, ip_ms, puerto_ms);
            free(ip_ms);
            free(puerto_ms);
            if(nuevo_memory_stick == NULL){
                log_error(logger, "No se pudo crear metadata para Memory Stick");
                break;
            }
            agregar_memory_stick_a_lista(nuevo_memory_stick);

            // Enviar ID asignado
            send(socket_cliente, &nuevo_memory_stick->id_stick, sizeof(int), 0);
            
            //TODO enviar a facu memoria actualizada
            if (socket_ks_push == -1)
            {
                log_info(logger, "No se pudo enviar memoria actualizada porque el Kernel Scheduler no está conectado.");
            }
            else
            {
                send_nueva_memoria_disponible(socket_ks_push, nuevo_memory_stick->tamanio, obtener_memoria_real_total());
                log_info(logger, "Se envio memoria actualizada a Kernel Scheduler con la memoria nueva y la total");
            }

            // Retornamos true para no cerrar este socket al terminar el hilo
            return true;
        }
        case HANDSHAKE_MEMORY_STICK_PUSH:{            
            int id_stick;
            recv_mensaje_handshake(socket_cliente,&id_stick);
            log_info(logger, "## Memory Stick con ID %d Conectando Canal Notificaciones - Socket: %d", id_stick, socket_cliente);
            
            t_memory_stick* stick = buscar_memory_stick_por_id(id_stick);
            if (stick == NULL) {
                log_error(logger, "No se encontro el Memory Stick con ID %d para canal notificaciones", id_stick);
                break;
            }
            stick->socket_push = socket_cliente;
            
            tipo_cliente = MEMORY_STICK;
            nombre_cliente = "Memory Stick";
            id_cliente = id_stick;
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
                // Actualizar PC y registros del contexto
                proceso->contexto.pc = contexto_actualizado->pc;
                proceso->contexto.ax = contexto_actualizado->ax;
                proceso->contexto.bx = contexto_actualizado->bx;
                proceso->contexto.cx = contexto_actualizado->cx;
                proceso->contexto.dx = contexto_actualizado->dx;
                proceso->contexto.eax = contexto_actualizado->eax;
                proceso->contexto.ebx = contexto_actualizado->ebx;
                proceso->contexto.ecx = contexto_actualizado->ecx;
                proceso->contexto.edx = contexto_actualizado->edx;
                proceso->contexto.si = contexto_actualizado->si;
                proceso->contexto.di = contexto_actualizado->di;
                
                // Liberar la tabla de segmentos recibida (copia del CPU) ya que el KM es el dueño del estado real
                list_destroy_and_destroy_elements(contexto_actualizado->tabla_segmentos, free);
                
                log_info(logger, "## PID: %d - Contexto Actualizado. Registros: AX:%d, BX:%d, CX:%d, DX:%d, EAX:%d, EBX:%d, ECX:%d, EDX:%d, SI:%d, DI:%d, PC:%d", 
                         proceso->pid, proceso->contexto.ax, proceso->contexto.bx, proceso->contexto.cx, proceso->contexto.dx,
                         proceso->contexto.eax, proceso->contexto.ebx, proceso->contexto.ecx, proceso->contexto.edx,
                         proceso->contexto.si, proceso->contexto.di, proceso->contexto.pc);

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
            
            compactar_memoria();
            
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
            if(dato_memoria == NULL){
                log_error(logger, "## PID: %d - Lectura fallida, enviando el buffer vacio", pid);
                dato_memoria = calloc(tamanio_a_leer,1); //como malloc pero que inicializa todos los bits a 0
            }
            send_dato_memoria_encontrado(socket_cliente, dato_memoria, tamanio_a_leer);
            free(dato_memoria);
            break;
        }
        case PEDIDO_ESCRITURA_EN_MEMORIA:{

            int pid;
            int dir_fisica;
            void* dato_a_guardar = NULL;
            int tamanio_a_guardar;

            recv_guardar_dato_memoria(socket_cliente, &pid, &dir_fisica, &dato_a_guardar, &tamanio_a_guardar);

            log_info(logger, "## PID: %d - Escritura - Dir. Fisica: %d, Tamanio: %d", pid, dir_fisica, tamanio_a_guardar);
            
            char* confirmacion = escribir_memoria_en_stick(dir_fisica, dato_a_guardar, tamanio_a_guardar);
            send_mensajeConexion(socket_cliente, confirmacion);
            free(dato_a_guardar);
            free(confirmacion);
            break;
        }
        case RESOLVER_DIRECCION_FISICA: {
            uint32_t dir_fisica;
            int tamanio;
            recv_resolver_direccion_fisica(socket_cliente, &dir_fisica, &tamanio);

            log_info(logger, "## Resolucion de dir. fisica %u, tamanio %d", dir_fisica, tamanio);

            t_list* fragmentos = list_create();
            uint32_t dir_actual = dir_fisica;
            int bytes_restantes = tamanio;

            while (bytes_restantes > 0) {
                t_memory_stick* stick = buscar_memory_stick_por_direccion(dir_actual);
                if (stick == NULL) {
                    log_error(logger, "## Resolucion fallida: no hay stick para dir. fisica %u", dir_actual);
                    list_destroy_and_destroy_elements(fragmentos, (void(*)(void*))destruir_fragmento_stick);
                    fragmentos = list_create();
                    break;
                }

                int disponibles = stick->bytes_disponibles_desde(stick, dir_actual);
                int bytes_en_este = bytes_restantes < disponibles ? bytes_restantes : disponibles;
                int offset_local = stick->offset_local(stick, dir_actual);

                t_fragmento_stick* f = crear_fragmento_stick(
                    stick->id_stick, stick->ip, stick->puerto, offset_local, bytes_en_este
                );
                list_add(fragmentos, f);

                dir_actual += bytes_en_este;
                bytes_restantes -= bytes_en_este;
            }

            send_fragmentos_direccion_fisica(socket_cliente, fragmentos);
            list_destroy_and_destroy_elements(fragmentos, (void(*)(void*))destruir_fragmento_stick);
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
    return false;
}



void* procesar_cliente(void* args){
    args_cliente *contexto = (args_cliente*) args;

    bool keep_socket_open = procesarConexion(contexto->logger, contexto->server_name, contexto->cliente_fd);

    if (!keep_socket_open) {
        close(contexto->cliente_fd);
    }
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

