#include "../include/main.h"

int tam_max_segmento_global = 0;//Variable para almacenar el limite de tamaño de los segmentos

int main(int argc, char* argv[]) { //Al ejecutarse recibe la direccion del config y su identificador para poder comunicarse con los demas

    saludar("cpu");


    char* id_cpu; //id propia del cpu

    int socket_ms = -1;  //Socket para Memory Stick
    int socket_ks = -1;  //Socket para Kernel Scheduler
    int socket_km = -1; //Socket para Kernel memory
    
    char* ip_ms;
    char* ip_ks;
    char* ip_km;

    char* puerto_ms;
    char* puerto_ks;
    char* puerto_km;

    /*--------------------LOGGER---------------------------*/

    //Inicializo las variables
    t_log* logger = NULL; 

    if(argc!=3){//Si no recibo el config y el identificador por argumento, entonces esta mal inicializado.
        printf( "Cantidad de parametros incorrecta");
        //terminar_programa(logger, config, socket_ms);
        return EXIT_FAILURE;
    }

    crear_config(argv[1]);

    logger = log_create("cpu.log","cpu",true,log_level_from_string(obtener_log_level()));

    id_cpu = argv[2];

    log_info(logger,"Inicializacion del log de CPU");

    log_info(logger, "CPU: %s intentando conectar a Memory Stick en IP: %s, puerto: %s", id_cpu, ip_ms = obtener_ip_memory_stick(), puerto_ms= obtener_puerto_memory_stick());

    /*---------------------CONEXION A MEMORY STICK---------------------------*/
    //Creo una conexion con el servidor Memory Stick
    socket_ms = crear_conexion(logger, "Memory Stick", obtener_ip_memory_stick(), obtener_puerto_memory_stick());

    if(socket_ms != -1){
        send_mensajeConexion(socket_ms, id_cpu);
        log_info(logger, "Conectado a Memory Stick");
    } else {
        log_error(logger, "Fallo al conectar a Memory Stick");
    }

    /*---------------------CONEXION A KERNEL SCHEDULER---------------------------*/
    //Creo una conexion con el servidor Kernel Scheduler
    log_info(logger, "CPU: %s intentando conectar a Kernel Scheduler en IP: %s, puerto: %s", id_cpu, ip_ks = obtener_ip_kernel_scheduler(), puerto_ks = obtener_puerto_kernel_scheduler());

    socket_ks = crear_conexion(logger, "Kernel Scheduler", obtener_ip_kernel_scheduler(), obtener_puerto_kernel_scheduler());
    
    if(socket_ks != -1){
        op_code handshake_cpu = HANDSHAKE_CPU;
        int id_cpu_int = atoi(id_cpu);
        send_mensaje_handshake(socket_ks, handshake_cpu, id_cpu_int);
        log_info(logger, "Conectado a Kernel Scheduler");
    } else {
        log_error(logger, "Fallo al conectar a Kernel Scheduler");
    }

    /*---------------------CONEXION A KERNEL MEMORY---------------------------*/
    socket_km = crear_conexion(logger, "Kernel Memory", ip_km = obtener_ip_kernel_memory(), puerto_km = obtener_puerto_kernel_memory());

     if(socket_km != -1){
        op_code handshake_cpu = HANDSHAKE_CPU;
        int id_cpu_int = atoi(id_cpu);
        send_mensaje_handshake(socket_km, handshake_cpu, id_cpu_int);
        
        
        recv(socket_km, &tam_max_segmento_global, sizeof(int), 0);
        log_info(logger, "Tam. max. de segmento recibido: %d", tam_max_segmento_global);
        //tam_max_segmento_global=256; //Valor de prueba

        log_info(logger, "Conectado a Kernel Memory. Tam. Max. Seg: %d", tam_max_segmento_global);
    } else {
        log_error(logger, "Fallo al conectar a Kernel Memory");
    }

    /*---------------------LOGICA DEL CPU---------------------------*/

    // --- INICIO PRUEBA TEMPORAL ---
    log_info(logger, "[PRUEBA] Pidiendo contexto a Kernel Memory de PID 1...");
    send_pedir_contexto(socket_km, 1);
    t_contexto* ctx_prueba = recibir_contexto(socket_km);
    log_info(logger, "[PRUEBA] Contexto recibido exitosamente! PID: %d, PC: %d", ctx_prueba->pid, ctx_prueba->pc);

    log_info(logger, "[PRUEBA] Pidiendo instruccion (Fetch) para PID 1, PC 0...");
    send_pedir_instruccion(socket_km, 1, 0);
    char* instruccion_prueba = recibir_instruccion(socket_km);
    log_info(logger, "[PRUEBA] Instruccion recibida: %s", instruccion_prueba);
    free(instruccion_prueba);

    log_info(logger, "[PRUEBA] Actualizando contexto en Kernel Memory...");
    ctx_prueba->pc = 1; // Modificamos el PC para simular ejecucion
    enviar_contexto_a_memoria(socket_km, ctx_prueba);
    log_info(logger, "[PRUEBA] Contexto actualizado enviado exitosamente!");
    
    destruir_contexto(ctx_prueba);
    // --- FIN PRUEBA TEMPORAL ---



    log_info(logger, "CPU listo para recibir procesos del Kernel.");
    
    while(1){
        op_code cop = obtener_op_code(socket_ks);

        if(cop == DISPATCH){
            int pid;
            recv_dispatch(socket_ks, &pid); //Recibo el PID desde el scheduler

            //Pide y recibe el contexto del KMemory
            send_pedir_contexto(socket_km,pid); 
            t_contexto* contexto_actual = recibir_contexto(socket_km);

            //Iniciamos el ciclo de instruccion
            iniciar_ciclo_instruccion(socket_ks, socket_km, logger, contexto_actual); //Termina si hubo una syscall o interrupcion

            destruir_contexto(contexto_actual);//Libero el contexto local, para esperar otro proceso
        } else {
            log_error(logger,"Se recibio un codigo inesperado del Scheduler");
            break;
        }
    }

    int sockets_a_cerrar[] = {socket_km, socket_ks, socket_ms};
    terminar_programa(logger, sockets_a_cerrar, 3);
    return 0;
}