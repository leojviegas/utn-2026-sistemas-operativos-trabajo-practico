#include "../include/gestion_memoria.h"

// =========================================================
// VARIABLES Y ESTRUCTURAS PRIVADAS
// =========================================================

// Al ponerle 'static', la variable se vuelve PRIVADA de este archivo.
// Nadie desde afuera puede tocar la lista directamente.
static t_list* lista_memory_sticks = NULL;
static t_list* lista_bloques_de_memoria = NULL;
static int contador_id_memory_stick = 0; // Contador para asignar IDs únicos a cada memory stick

pthread_mutex_t mutex_lista_memory_sticks;
pthread_mutex_t mutex_lista_bloques_de_memoria;
pthread_mutex_t mutex_contador_id;

static int id_buscado;
static bool _memory_stick_tiene_id(void* ms) {
    return ((t_memory_stick*)ms)->id_stick == id_buscado;
}

static int tamanio_segmento_buscado;
static bool _es_bloque_libre_y_mayor_o_igual(void* b) {
    t_bloque_de_memoria* bloque = (t_bloque_de_memoria*)b;
    return bloque->tipo == LIBRE && calcular_tamanio_bloque(bloque) >= tamanio_segmento_buscado;
}

static void* _min_tamanio(void* b1, void* b2) {
    t_bloque_de_memoria* bloque1 = (t_bloque_de_memoria*)b1;
    t_bloque_de_memoria* bloque2 = (t_bloque_de_memoria*)b2;
    return calcular_tamanio_bloque(bloque1) <= calcular_tamanio_bloque(bloque2) ? bloque1 : bloque2;
}

static bool _es_bloque_libre(void* b) {
    t_bloque_de_memoria* bloque = (t_bloque_de_memoria*)b;
    return bloque->tipo == LIBRE;
}

static void* _max_tamanio(void* b1, void* b2) {
    t_bloque_de_memoria* bloque1 = (t_bloque_de_memoria*)b1;
    t_bloque_de_memoria* bloque2 = (t_bloque_de_memoria*)b2;
    return calcular_tamanio_bloque(bloque1) >= calcular_tamanio_bloque(bloque2) ? bloque1 : bloque2;
}

// =========================================================
// FUNCIONES DE INICIALIZACION
// =========================================================

void inicializar_lista_memory_stick() {
    lista_memory_sticks = list_create();
    pthread_mutex_init(&mutex_lista_memory_sticks, NULL);
    pthread_mutex_init(&mutex_contador_id, NULL);
    log_info(logger, "Lista de memory sticks inicializada");
}

void inicializar_lista_bloques_de_memoria() {
    lista_bloques_de_memoria = list_create();
    pthread_mutex_init(&mutex_lista_bloques_de_memoria, NULL);
    log_info(logger, "Lista de bloques de memoria inicializada");
}

// =========================================================
// FUNCIONES DE MEMORY STICKS
// =========================================================

static bool memory_stick_contiene_direccion_impl(t_memory_stick* self, uint32_t direccion){
    if(self == NULL) return false;

    return direccion >= self->base_global && direccion < self->limite_global;
}

static int memory_stick_offset_local_impl(t_memory_stick* self, uint32_t direccion){
    if (self == NULL) return -1;
    if (!self->contiene_direccion(self, direccion)) return -1;

    return direccion - self->base_global;
}

static int memory_stick_bytes_disponibles_desde_impl(t_memory_stick* self, uint32_t direccion){
    if(self == NULL || !self->contiene_direccion(self, direccion)) return -1;

    return self->limite_global - direccion;
}

static bool memory_stick_puede_atender_rango_impl(t_memory_stick* self, uint32_t direccion, int tam){
    if(self == NULL || tam<=0 || !self->contiene_direccion(self, direccion)) return false;

    int bytes_disponibles = self->bytes_disponibles_desde(self,direccion);
    return bytes_disponibles >= tam;
}

t_memory_stick* crear_memory_stick(int tamanio, int socket, char* ip, char* puerto) {
    t_memory_stick* nms = malloc(sizeof(t_memory_stick)); //nms = nuevo memory stick
    if(nms == NULL) return NULL;

    uint32_t base_global = obtener_memoria_real_total();

    nms->id_stick = obtener_nuevo_id_memory_stick();
    nms->tamanio = tamanio;
    nms->socket = socket;
    nms->socket_push = -1;
    nms->ip = strdup(ip);
    nms->puerto = strdup(puerto);
    pthread_mutex_init(&nms->mutex_socket, NULL);
    nms->base_global = base_global;
    nms->limite_global = base_global + tamanio;

    nms->contiene_direccion = memory_stick_contiene_direccion_impl;
    nms->offset_local = memory_stick_offset_local_impl;
    nms->bytes_disponibles_desde = memory_stick_bytes_disponibles_desde_impl;
    nms->puede_atender_rango = memory_stick_puede_atender_rango_impl;

    return nms;
}

t_memory_stick* buscar_memory_stick_por_id(int id) {
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    id_buscado = id;
    t_memory_stick* encontrado = list_find(lista_memory_sticks, _memory_stick_tiene_id);
    pthread_mutex_unlock(&mutex_lista_memory_sticks);
    return encontrado;
}

int obtener_nuevo_id_memory_stick() {
    int id;
    pthread_mutex_lock(&mutex_contador_id);
    id = contador_id_memory_stick;
    contador_id_memory_stick++; // Se incrementa para la próxima llamada
    pthread_mutex_unlock(&mutex_contador_id);
    return id;
}

void agregar_memory_stick_a_lista(t_memory_stick* nuevo_memory_stick) {
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    list_add(lista_memory_sticks, nuevo_memory_stick);
    log_info(logger,
        "Memory Stick de %d bytes con ID %d agregado a la lista. Rango global: [%d, %d)",
        nuevo_memory_stick->tamanio,
        nuevo_memory_stick->id_stick,
        nuevo_memory_stick->base_global,
        nuevo_memory_stick->limite_global
    );
    pthread_mutex_unlock(&mutex_lista_memory_sticks);

    agregar_bloque_libre_a_lista(nuevo_memory_stick->tamanio);
    log_info(logger, "Tamaño actual de la memoria real: %d bytes", obtener_memoria_real_total());
}

void eliminar_memory_stick_de_lista(int id_stick) {
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    id_buscado = id_stick;
    t_memory_stick* memory_stick = list_remove_by_condition(lista_memory_sticks, _memory_stick_tiene_id);
    pthread_mutex_unlock(&mutex_lista_memory_sticks);

    if (memory_stick != NULL) {
        if (memory_stick->socket != -1) {
            close(memory_stick->socket);
        }
        if (memory_stick->socket_push != -1) {
            close(memory_stick->socket_push);
        }
        free(memory_stick->ip);
        free(memory_stick->puerto);
        pthread_mutex_destroy(&memory_stick->mutex_socket);
        free(memory_stick->ip);
        free(memory_stick->puerto);
        free(memory_stick);
        log_info(logger, "## Memory Stick con ID %d eliminada de la lista", id_stick);
        log_info(logger, "Tamaño actual de la memoria real: %d bytes", obtener_memoria_real_total());
    }
}

uint32_t obtener_memoria_real_total() {
    uint32_t total = 0;
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    for(int i = 0; i < list_size(lista_memory_sticks); i++) {
        t_memory_stick* ms = list_get(lista_memory_sticks, i);
        total += ms->tamanio;
    }
    pthread_mutex_unlock(&mutex_lista_memory_sticks);
    return total;
}

t_memory_stick* buscar_memory_stick_por_direccion(uint32_t direccion){
    t_memory_stick* encontrado = NULL;
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    for (int i = 0; i < list_size(lista_memory_sticks); i++) {
        t_memory_stick* stick = list_get(lista_memory_sticks, i);

        if (stick->contiene_direccion(stick, direccion)) {
            encontrado = stick;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_memory_sticks);

    return encontrado;
}

t_list* buscar_sticks_por_rango(uint32_t dir_fisica, int tam) {
    t_list* sticks_involucrados = list_create();
    uint32_t bytes_procesados = 0;
    
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    while (bytes_procesados < tam) {
        t_memory_stick* stick_actual = NULL;
        for (int i = 0; i < list_size(lista_memory_sticks); i++) {
            t_memory_stick* stick = list_get(lista_memory_sticks, i);
            if (stick->contiene_direccion(stick, dir_fisica + bytes_procesados)) {
                stick_actual = stick;
                break;
            }
        }
        
        if (stick_actual != NULL) {
            t_stick_info* info = malloc(sizeof(t_stick_info));
            info->id = stick_actual->id_stick;
            info->ip = strdup(stick_actual->ip);
            info->puerto = strdup(stick_actual->puerto);
            info->base_fisica = stick_actual->base_global;
            info->limite_fisico = stick_actual->limite_global;
            list_add(sticks_involucrados, info);
            
            int offset = stick_actual->offset_local(stick_actual, dir_fisica + bytes_procesados);
            int max_en_este = (stick_actual->limite_global - stick_actual->base_global + 1) - offset;
            bytes_procesados += max_en_este;
        } else {
            break;
        }
    }
    pthread_mutex_unlock(&mutex_lista_memory_sticks);
    
    return sticks_involucrados;
}

bool rango_memoria_global_valido(uint32_t direccion_fisica, int tam){
    if (tam <= 0) return false;

    uint32_t memoria_total = obtener_memoria_real_total();
    if( (uint32_t)tam > memoria_total) return false;
    if (direccion_fisica > memoria_total - (uint32_t)tam) return false;

    return true;
}

char* leer_memoria_en_stick(int dir_fisica, int tamanio_a_leer) {
    if(!rango_memoria_global_valido( (uint32_t)dir_fisica, tamanio_a_leer)) {
        log_error(logger, "Lectura fuera de rango. Dir fisica: %d, tamanio: %d", dir_fisica, tamanio_a_leer);
        return NULL;
    }

    char* buffer_final = malloc(tamanio_a_leer + 1);
    if (buffer_final == NULL) {
        log_error(logger, "No se pudo reservar buffer para lectura de memoria");
        return NULL;
    }

    uint32_t direccion_actual = (uint32_t) dir_fisica;
    int bytes_restantes = tamanio_a_leer;
    int offset_buffer = 0;

    while (bytes_restantes > 0){
        t_memory_stick* stick = buscar_memory_stick_por_direccion(direccion_actual);
        if (stick == NULL) {
            log_error(logger, "No se encontro Memory Stick para direccion fisica %u", direccion_actual);
            free(buffer_final);
            return NULL;
        }

        int disponibles = stick->bytes_disponibles_desde(stick, direccion_actual);
        int bytes_a_leer = bytes_restantes < disponibles ? bytes_restantes: disponibles;
        int offset_local = stick->offset_local(stick, direccion_actual);

        pthread_mutex_lock(&stick->mutex_socket);
        if(!send_mem_stick_read(stick->socket, offset_local, bytes_a_leer)) {
            pthread_mutex_unlock(&stick->mutex_socket);
            log_error(logger, "Error enviando pedido de lectura a Memory Stick %d", stick->id_stick);
            free(buffer_final);
            return NULL;
        }

        void* contenido = NULL;
        int bytes_leidos = 0;

        if (!recv_mem_stick_read_ok(stick->socket, &contenido, &bytes_leidos)) {
            pthread_mutex_unlock(&stick->mutex_socket);
            log_error(logger, "Error recibiendo lectura de Memory Stick %d", stick->id_stick);
            free(buffer_final);
            return NULL;
        }
        pthread_mutex_unlock(&stick->mutex_socket);

        if (bytes_leidos != bytes_a_leer) {
            log_error(logger,
                "Memory Stick %d devolvio tamanio inesperado. Esperado: %d, recibido: %d",
                stick->id_stick,
                bytes_a_leer,
                bytes_leidos
            );
            free(contenido);
            free(buffer_final);
            return NULL;
        }        

        memcpy(buffer_final + offset_buffer, contenido, bytes_leidos);
        free(contenido);

        log_info(logger,
            "Lectura Memory Stick %d - Dir global: %u, Offset local: %d, Tamanio: %d",
            stick->id_stick,
            direccion_actual,
            offset_local,
            bytes_a_leer
        );

        direccion_actual += bytes_a_leer;
        offset_buffer += bytes_a_leer;
        bytes_restantes -= bytes_a_leer;
    }
    buffer_final[tamanio_a_leer] = '\0';
    return buffer_final;
}

char* escribir_memoria_en_stick(int dir_fisica, void* dato_a_guardar, int tamanio_a_escribir) {
    if (dato_a_guardar == NULL) {
        log_error(logger, "Escritura invalida: dato NULL");
        return strdup("ERROR");
    }

    if (!rango_memoria_global_valido((uint32_t)dir_fisica, tamanio_a_escribir)) {
        log_error(logger,
            "Escritura fuera de rango. Dir fisica: %d, tamanio: %d",
            dir_fisica,
            tamanio_a_escribir
        );
        return strdup("ERROR");
    }

    uint32_t direccion_actual = (uint32_t)dir_fisica;
    int bytes_restantes = tamanio_a_escribir;
    int offset_dato = 0;

    while(bytes_restantes > 0){
        t_memory_stick* stick = buscar_memory_stick_por_direccion(direccion_actual);
        if(stick == NULL){
            log_error(logger, "No se encontro Memory Stick para direccion fisica %u", direccion_actual);
            return strdup("ERROR");
        }

        int disponibles = stick->bytes_disponibles_desde(stick, direccion_actual);
        int bytes_a_escribir = bytes_restantes < disponibles ? bytes_restantes : disponibles;
        int offset_local = stick->offset_local(stick, direccion_actual);

        pthread_mutex_lock(&stick->mutex_socket);
        if (!send_mem_stick_write(
                stick->socket,
                offset_local,
                (char*) dato_a_guardar + offset_dato,
                bytes_a_escribir
            )) {
            pthread_mutex_unlock(&stick->mutex_socket);
            log_error(logger, "Error enviando escritura a Memory Stick %d", stick->id_stick);
            return strdup("ERROR");
        }

        if (!recv_mem_stick_write_ok(stick->socket)) {
            pthread_mutex_unlock(&stick->mutex_socket);
            log_error(logger, "Error recibiendo confirmacion de escritura de Memory Stick %d", stick->id_stick);
            return strdup("ERROR");
        }
        pthread_mutex_unlock(&stick->mutex_socket);

        log_info(logger,
            "Escritura Memory Stick %d - Dir global: %u, Offset local: %d, Tamanio: %d",
            stick->id_stick,
            direccion_actual,
            offset_local,
            bytes_a_escribir
        );

        direccion_actual += bytes_a_escribir;
        offset_dato += bytes_a_escribir;
        bytes_restantes -= bytes_a_escribir;
    }

    return strdup("OK");
}

bool mover_rango_memoria(uint32_t origen, uint32_t destino, int tam){
    char* bytes = leer_memoria_en_stick((int)origen, tam);
    if(bytes == NULL){
        log_error(logger, "mover_rango_memoria: fallo lectura en origen %u", origen);
        return false;
    }
    char* resultado = escribir_memoria_en_stick((int)destino, bytes, tam);
    bool ok = strcmp(resultado, "OK") == 0;
    if(!ok){
        log_error(logger, "mover_rango_memoria: fallo escritura en destino %u", destino);
    }
    free(bytes);
    free(resultado);
    return ok;
}

void compactar_memoria(){
    //Bloqueamos lista de bloques en mem para que nadie la toque mientras compactamos
    // leemos el limite del ultimo bloque de la lista (ya que los bloques cubren toda la mem de corrido ese valor va a ser el total de memoria disponible)
    //Inicializamos next_base en 0, que es el puntero que va a rastrear hacia donde va el prox segmento compactado
    pthread_mutex_lock(&mutex_lista_bloques_de_memoria);
    uint32_t memoria_total = ((t_bloque_de_memoria*)list_get(lista_bloques_de_memoria, list_size(lista_bloques_de_memoria) -1))->limite;
    uint32_t next_base = 0;

    // Iteramos la lista de bloques entera (esta ya. esta ordenada por direccion creciente)
    // los bloques siempre se agregan al final cuando se conecta un nuevo stick y nunca se reordenan
    // Los bloques libre los salteamos, solo nos interesan aquellos ocupados, que son los que debemos reubicar
    for(int i = 0; i < list_size(lista_bloques_de_memoria); i++){
        t_bloque_de_memoria* bloque = list_get(lista_bloques_de_memoria, i);
        if(bloque->tipo != OCUPADO) continue;

        //Tomamos el tamaño del segmento y chequeamos si su base es la misma que next_base
        //De ser distintos es porque hay un hueco (bloque->base mayor que next_base)
        //Ahi llamamos a mover_rango_memoria y movemos este bloque de memoria a next_base (donde actualmente esta libre)
        int tam = calcular_tamanio_bloque(bloque);
        if(bloque->base != next_base){
            if (!mover_rango_memoria(bloque->base, next_base, tam)){
                log_error(logger, "compactar_memoria: fallo moviendo segmento PID %d seg %d", bloque->pid, bloque->id_segmento);
                pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
                return;
            }

            //Los bytes se movieron en memoria fisica, pero necesitamos actualizar la tabla de segmentos
            //buscamos el proceso por pid, lockeamos su tabla
            //encontramos el segmento correspondiente de su tabla de segmentos y lo actualizamos
            t_proceso* proceso = obtener_proceso_por_pid(bloque->pid);
            if(proceso != NULL){
                pthread_mutex_lock(&proceso->contexto.mutex_tabla_segmentos);
                for(int j = 0; j < list_size(proceso->contexto.tabla_segmentos); j++){
                    t_segmento* seg = list_get(proceso->contexto.tabla_segmentos,j);
                    if(seg->id_segmento == (uint32_t)bloque->id_segmento){
                        seg->base = next_base;
                        seg->limite = next_base + tam;
                        break;
                    }
                }
                pthread_mutex_unlock(&proceso->contexto.mutex_tabla_segmentos);
            }

            //Actualizamos el bloque iterado para que refleje la nueva posicion del segmento, sincronizando el bloque de km con la tabla segmentos del proceso
            bloque->base = next_base;
            bloque->limite = next_base + tam;
        }

        //Le sumamos al next_base el tamaño del bloque recien pasado, para que sepa cuando tiene que evaluar al siguiente
        next_base += tam;
    }

    //Eliminamos de todos los bloques de memoria aquellos que estan libres
    list_remove_and_destroy_by_condition(lista_bloques_de_memoria, _es_bloque_libre, free);

    //Si tras compactar queda espacio libre lo vamos a representar con un nuevo bloque libre
    // este bloque va a cubrir todo el espacio restante que queda
    if(next_base < memoria_total){
        t_bloque_de_memoria* bloque_libre_final = crear_bloque_memoria_libre(next_base, memoria_total);
        list_add(lista_bloques_de_memoria, bloque_libre_final);
    }

    log_info(logger, "Compactacion finalizada. Espacio libre consolidado desde %u hasta %u", next_base, memoria_total);

    //Desbloqueamos el mutex y ponemos el delay de compactacion
    pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);

    usleep(obtener_compaction_delay() * 1000);
}

// =========================================================
// FUNCIONES DE BLOQUES DE MEMORIA
// =========================================================

t_bloque_de_memoria* crear_bloque_memoria(t_tipo_bloque tipo_bloque, uint32_t base, uint32_t limite, int pid, int id_segmento) {
    t_bloque_de_memoria* bloque = malloc(sizeof(t_bloque_de_memoria));
    bloque->tipo = tipo_bloque;
    bloque->base = base;
    bloque->limite = limite;
    bloque->pid = pid; // No tiene PID porque está libre
    bloque->id_segmento = id_segmento; // No tiene ID de segmento porque está libre
    return bloque;
}

t_bloque_de_memoria* crear_bloque_memoria_libre(uint32_t base, uint32_t limite) {
    return crear_bloque_memoria(LIBRE, base, limite, -1, -1);
}

t_bloque_de_memoria* crear_bloque_memoria_ocupado(uint32_t base, uint32_t limite, int pid, int id_segmento) {
    return crear_bloque_memoria(OCUPADO, base, limite, pid, id_segmento);
}

void agregar_bloque_libre_a_lista(int tamanio) {
    pthread_mutex_lock(&mutex_lista_bloques_de_memoria);
    t_bloque_de_memoria* bloque_libre = NULL;
    if (list_is_empty(lista_bloques_de_memoria)) {
        // Si la lista está vacía, agregamos un bloque libre que representa toda la memoria
        bloque_libre = crear_bloque_memoria_libre(0, tamanio);
        list_add(lista_bloques_de_memoria, bloque_libre);
        log_trace(logger, "Primer bloque libre creado: Base = %d, Límite = %d", bloque_libre->base, bloque_libre->limite);
    } else {
        // Agregamos un nuevo bloque libre al final
        t_bloque_de_memoria* ultimo_bloque = list_get(lista_bloques_de_memoria, list_size(lista_bloques_de_memoria) - 1);
        bloque_libre = crear_bloque_memoria_libre(ultimo_bloque->limite, ultimo_bloque->limite + tamanio);
        list_add(lista_bloques_de_memoria, bloque_libre);
        log_trace(logger, "Nuevo bloque libre creado: Base = %d, Límite = %d", bloque_libre->base, bloque_libre->limite);
    }
    
    if (bloque_libre != NULL) {
        unir_bloques_libres(bloque_libre);
    }
    pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
}

int calcular_tamanio_bloque(t_bloque_de_memoria* bloque) {
    return bloque->limite - bloque->base;
}

int obtener_espacio_libre_total_en_memoria() {
    int total_libre = 0;
    for(int i = 0; i < list_size(lista_bloques_de_memoria); i++) {
        t_bloque_de_memoria* bloque = list_get(lista_bloques_de_memoria, i);
        if(bloque->tipo == LIBRE) {
            total_libre += calcular_tamanio_bloque(bloque);
        }
    }
    return total_libre;
}

t_bloque_de_memoria* obtener_bloque_libre_mas_grande() {
    t_bloque_de_memoria* bloque_mas_grande = NULL;

    
    t_list* bloques_libres = list_filter(lista_bloques_de_memoria, _es_bloque_libre);
    if (!list_is_empty(bloques_libres)) {
        bloque_mas_grande = (t_bloque_de_memoria*) list_get_maximum(bloques_libres, _max_tamanio);
    }
    list_destroy(bloques_libres);


    return bloque_mas_grande;
}

t_bloque_de_memoria* obtener_bloque_libre_mas_chico_mayor_a_segmento(int tamanio_segmento) {
    t_bloque_de_memoria* bloque_elegido = NULL;

    
    tamanio_segmento_buscado = tamanio_segmento;
    t_list* bloques_validos = list_filter(lista_bloques_de_memoria, _es_bloque_libre_y_mayor_o_igual);
    if (!list_is_empty(bloques_validos)) {
        bloque_elegido = (t_bloque_de_memoria*) list_get_minimum(bloques_validos, _min_tamanio);
    }
    list_destroy(bloques_validos);


    return bloque_elegido;
}

void unir_bloques_libres(t_bloque_de_memoria* bloque) {

    int index = -1;
    for(int i = 0; i < list_size(lista_bloques_de_memoria); i++) {
        if(list_get(lista_bloques_de_memoria, i) == bloque) {
            index = i;
            break;
        }
    }

    if (index == -1 || bloque->tipo != LIBRE) {
        return;
    }

    // Revisar bloque siguiente
    if (index < list_size(lista_bloques_de_memoria) - 1) {
        t_bloque_de_memoria* bloque_siguiente = list_get(lista_bloques_de_memoria, index + 1);
        if (bloque_siguiente->tipo == LIBRE) {
            bloque->limite = bloque_siguiente->limite;
            list_remove(lista_bloques_de_memoria, index + 1);
            free(bloque_siguiente);
        }
    }

    // Revisar bloque anterior
    if (index > 0) {
        t_bloque_de_memoria* bloque_anterior = list_get(lista_bloques_de_memoria, index - 1);
        if (bloque_anterior->tipo == LIBRE) {
            bloque_anterior->limite = bloque->limite;
            list_remove(lista_bloques_de_memoria, index);
            free(bloque);
        }
    }
}

// =========================================================
// FUNCIONES DE ASIGNACION Y SEGMENTOS
// =========================================================

t_segmento* crear_segmento(uint32_t id_segmento, uint32_t base, uint32_t limite) {
    t_segmento* nuevo_segmento = malloc(sizeof(t_segmento));
    nuevo_segmento->id_segmento = id_segmento;
    nuevo_segmento->base = base;
    nuevo_segmento->limite = limite;
    return nuevo_segmento;
}

int asignar_espacio_en_memoria(int pid, int id_segmento, int tamanio_segmento) {
    pthread_mutex_lock(&mutex_lista_bloques_de_memoria);
    int espacio_libre_total_en_memoria = obtener_espacio_libre_total_en_memoria();
    t_bloque_de_memoria *bloque_libre_mas_grande = NULL;
    t_bloque_de_memoria *bloque_libre_mas_chico_mayor_a_segmento = NULL;

    if (espacio_libre_total_en_memoria < tamanio_segmento) { // si el espacio libre total en memoria < tamanio_segmento
        // NO HAY ESPACIO EN MEMORIA, devolver opcode SIN_ESPACIO (segun el issue de facu este escenario no lo van a testear)
        pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
        log_error(logger, "No hay espacio suficiente en memoria para asignar el segmento. Espacio libre total: %d bytes, Tamaño del segmento: %d bytes", espacio_libre_total_en_memoria, tamanio_segmento);
        return OUT_OF_MEMORY;
    }

    else { // si el espacio libre total en memoria >= tamanio_segmento...
        bloque_libre_mas_grande = obtener_bloque_libre_mas_grande();
        if (calcular_tamanio_bloque(bloque_libre_mas_grande) < tamanio_segmento) { // si el hueco mas grande  encontrado es < tamanio_segmento
            pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
            return SE_REQUIERE_DESALOJO_POR_COMPACTACION;
        }
        else { // sino (si el hueco mas grande es >= tamanio_segmento --> en algun bloque libre (hueco) el segmento sí va a entrar)
            int base_nuevo_segmento;
            if (string_equals_ignore_case(obtener_allocation_strategy(), "BEST")) {
                bloque_libre_mas_chico_mayor_a_segmento = obtener_bloque_libre_mas_chico_mayor_a_segmento(tamanio_segmento);

                base_nuevo_segmento = colocar_segmento_en_bloque_libre(bloque_libre_mas_chico_mayor_a_segmento, pid, id_segmento, tamanio_segmento);
                pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
                agregar_segmento_a_proceso(pid, id_segmento, base_nuevo_segmento, tamanio_segmento);
                return base_nuevo_segmento;
            }
            else if (string_equals_ignore_case(obtener_allocation_strategy(), "WORST")) { // hueco mas grande ya calculado al ppio
                base_nuevo_segmento = colocar_segmento_en_bloque_libre(bloque_libre_mas_grande, pid, id_segmento, tamanio_segmento);
                pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
                agregar_segmento_a_proceso(pid, id_segmento, base_nuevo_segmento, tamanio_segmento);
                return base_nuevo_segmento;
            }
            else {
                log_error(logger, "Algoritmo de asignación desconocido: %s", obtener_allocation_strategy());
                pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
                return -1;
            }
        }
    }
}

uint32_t colocar_segmento_en_bloque_libre(t_bloque_de_memoria *bloque, int pid, int id_segmento, int tamanio_segmento) {
    bloque->tipo = OCUPADO;
    bloque->pid = pid;
    bloque->id_segmento = id_segmento;
    int espacio_sobrante = calcular_tamanio_bloque(bloque) - tamanio_segmento;
    if (espacio_sobrante > 0) {
        t_bloque_de_memoria* bloque_libre_sobrante = crear_bloque_memoria_libre(bloque->base + tamanio_segmento, bloque->limite);

        t_list_iterator* iterador = list_iterator_create(lista_bloques_de_memoria);
        while (list_iterator_has_next(iterador)) {
            if (list_iterator_next(iterador) == bloque) {
                list_iterator_add(iterador, bloque_libre_sobrante);
                break;
            }
        }
        list_iterator_destroy(iterador);
        bloque->limite = bloque->base + tamanio_segmento; // ajustar el límite del bloque ocupado al tamaño del segmento
    }
    return bloque->base; // Retorna la dirección física absoluta donde se colocó el segmento
}

int liberar_espacio_de_la_memoria(int pid, int id_segmento) {
    pthread_mutex_lock(&mutex_lista_bloques_de_memoria);
    t_bloque_de_memoria* bloque_a_liberar = NULL;
    int tamanio_liberado = 0;

    for (int i = 0; i < list_size(lista_bloques_de_memoria); i++) {
        t_bloque_de_memoria* bloque = list_get(lista_bloques_de_memoria, i);
        if (bloque->tipo == OCUPADO && bloque->pid == pid && bloque->id_segmento == id_segmento) {
            bloque_a_liberar = bloque;
            tamanio_liberado = calcular_tamanio_bloque(bloque);
            break;
        }
    }

    if (bloque_a_liberar != NULL) {
        bloque_a_liberar->tipo = LIBRE;
        bloque_a_liberar->pid = -1;
        bloque_a_liberar->id_segmento = -1;
        unir_bloques_libres(bloque_a_liberar);
        pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
        if (obtener_proceso_por_pid(pid) != NULL) {
            eliminar_segmento_de_proceso(pid, id_segmento);
        }
        log_info(logger, "PID: %d - Segmento: %d liberado correctamente (tamaño: %d bytes).", pid, id_segmento, tamanio_liberado);
       
        return tamanio_liberado;
    } else {
        
        log_warning(logger, "No se encontró el segmento %d del PID %d para liberar.", id_segmento, pid);
        pthread_mutex_unlock(&mutex_lista_bloques_de_memoria);
        return -1;
    }
}

void agregar_segmento_a_proceso(int pid, uint32_t id_segmento, uint32_t base_segmento, int tamanio_segmento) {
    t_proceso *proceso = obtener_proceso_por_pid(pid);
    if (proceso != NULL) {
        t_segmento *nuevo_segmento = crear_segmento(id_segmento, base_segmento, base_segmento + tamanio_segmento);
        pthread_mutex_lock(&proceso->contexto.mutex_tabla_segmentos);
        list_add(proceso->contexto.tabla_segmentos, nuevo_segmento);
        pthread_mutex_unlock(&proceso->contexto.mutex_tabla_segmentos);
    } else {
        log_warning(logger, "No se pudo agregar el segmento: Proceso con PID %d no encontrado.", pid);
    }
}

void eliminar_segmento_de_proceso(int pid, uint32_t id_segmento_a_eliminar) {

    t_proceso* proceso = obtener_proceso_por_pid(pid);
    if (proceso != NULL) {
        t_list* tabla = proceso->contexto.tabla_segmentos;
        pthread_mutex_lock(&proceso->contexto.mutex_tabla_segmentos);
        for (int i = 0; i < list_size(tabla); i++) {
            t_segmento* segmento = list_get(tabla, i);
            if (segmento->id_segmento == id_segmento_a_eliminar) {
                list_remove_and_destroy_element(tabla, i, free);
                break;
            }
        }
        pthread_mutex_unlock(&proceso->contexto.mutex_tabla_segmentos);
    } else {
        log_warning(logger, "No se pudo eliminar el segmento: Proceso con PID %d no encontrado.", pid);
    }
}