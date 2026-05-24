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

        // Kernel Memory responde con un paquete que trae HANDSHAKE_CPU como opcode
        // y SEGMENT_MAX_SIZE como payload. Sin esto la MMU no puede traducir
        // direcciones logicas a fisicas (necesita el tam_max para el modulo).
        op_code respuesta_km = obtener_op_code(socket_km);
        if (respuesta_km != HANDSHAKE_CPU) {
            log_error(logger, "Respuesta inesperada de Kernel Memory en handshake: %d", respuesta_km);
            int sockets_a_cerrar[] = {socket_km, socket_ks, socket_ms};
            terminar_programa(logger, sockets_a_cerrar, 3);
            return EXIT_FAILURE;
        }

        if (!recv_mensaje_handshake(socket_km, &tam_max_segmento_global)) {
            log_error(logger, "Fallo al recibir SEGMENT_MAX_SIZE de Kernel Memory");
            int sockets_a_cerrar[] = {socket_km, socket_ks, socket_ms};
            terminar_programa(logger, sockets_a_cerrar, 3);
            return EXIT_FAILURE;
        }

        log_info(logger, "Conectado a Kernel Memory. Tam. Max. Seg: %d", tam_max_segmento_global);
    } else {
        log_error(logger, "Fallo al conectar a Kernel Memory");
    }

    /*---------------------LOGICA DEL CPU---------------------------*/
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