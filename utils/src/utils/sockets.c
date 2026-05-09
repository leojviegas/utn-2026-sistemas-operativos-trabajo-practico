#include "./sockets.h"


int inciarServidor(t_log* logger,const char* server_name, char* ip, char* puerto){
    
    int socket_servidor;

	struct addrinfo hints, *servinfo, *p;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;


	getaddrinfo(ip, puerto, &hints, &servinfo);

	// Creamos el socket de escucha del servidor
	socket_servidor = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);

	// Permitimos reutilizar el puerto después de cerrar la conexión
	//int reuse = 1;
	//setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

	// Asociamos el socket a un puerto
	bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

	// Escuchamos las conexiones entrantes
	listen(socket_servidor, SOMAXCONN);

	freeaddrinfo(servinfo);
	log_info(logger, "Escuchando en %s %s %s \n", ip,puerto,server_name);

	return socket_servidor;
}

int esperar_cliente(t_log* logger,const char*server_name,int socket_servidor)
{
	
	// Aceptamos un nuevo cliente
	int socket_cliente;

	//accept es bloqueante, el servidor se queda en accept esparndo a que se conecte un cliente
	socket_cliente = accept(socket_servidor,NULL,NULL);
	log_info(logger, "Cliente conectado a %s",server_name);

	return socket_cliente;
}


//Crear conexion, se conecta con el sservidor
int crear_conexion(t_log* logger,const char* server_name,char *ip, char* puerto)
{
	struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	//recibe getaddrinfo, y guarda en server_info un puntero que apunta a los datos
	//necesarios para crear el socket
	getaddrinfo(ip, puerto, &hints, &server_info);

	// Ahora vamos a crear el socket.
	int socket_cliente = 0;
	socket_cliente = socket(server_info->ai_family,
                         server_info->ai_socktype,
                         server_info->ai_protocol);
	// Ahora que tenemos el socket, vamos a conectarlo

	//No se pudo crear el socket
	if(socket_cliente == -1){
		log_error(logger,"Error creando al crear el socket");
		return 0;
	}


	//Error al conectarse
	if(connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) == -1){
		log_error(logger,"Error al conectar al %s\n",server_name);
		freeaddrinfo(server_info);
		return -1;
	}else{
		log_info(logger,"## Conectado en %s %s %s \n",ip,puerto,server_name);
	}


	freeaddrinfo(server_info);

	return socket_cliente;
}


void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}
