#include <utils/hello.h>

int main(int argc, char* argv[]) {
    saludar("io");

    int socket= -1;
    char* ip;
    char* puerto;
    char* id;
    /*--------------------LOGGER---------------------------*/

    //Inicializo las variables
    t_log* logger = NULL; 
    t_config* config = NULL;

    logger = log_create("io.log","io",true,LOG_LEVEL_INFO);

    if(argc!=3){ // Validamos parametros
        log_error(logger, "Parametros incorrectos");
        terminar_programa(logger, config, socket);
        return EXIT_FAILURE;
    }

    log_info(logger,"Inicializo log de io");

    id = argv[2];

     /*--------------------CONFIG---------------------------*/
    config = config_create(argv[1]);

     if(config==NULL){ //Si no se encontro el archivo, config devuelve NULL => termino el programa
        log_error(logger, "No se pudo leer el config");
        terminar_programa(logger, config, socket_ms);
        return EXIT_FAILURE;
    }

	//valor = config_get_string_value(config,"CLAVE"); //Le voy a pasar su ID como clave
	ip = config_get_string_value(config,"IP");
	puerto = config_get_string_value(config,"PUERTO");

    log_info(logger, "CPU: %s intentando conectar a IP: %s, puerto: %s", id, ip, puerto);

    //Creo una conexion con el servidor, para eso paso el nombre del servidor,
    //la ip donde esta el servidor y el puerto de escucha del servidor.
    socket= crear_conexion(logger,"KS",ip,puerto);
    
    send_mensajeConexion(socket,id);
   

    //Usamos la funcion para el cierre exitoso
    terminar_programa(logger, config, socket);


    return 0;
}
