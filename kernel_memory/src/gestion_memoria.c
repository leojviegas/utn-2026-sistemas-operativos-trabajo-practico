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

t_memory_stick* crear_memory_stick(int tamanio, int socket) {
    t_memory_stick* nuevo_memory_stick = malloc(sizeof(t_memory_stick));
    nuevo_memory_stick->id_stick = obtener_nuevo_id_memory_stick();
    nuevo_memory_stick->tamanio = tamanio;
    nuevo_memory_stick->socket_cliente = socket;
    
    // Inicializar el semáforo en 0 (esperando respuesta)
    sem_init(&nuevo_memory_stick->semaforo_para_respuesta, 0, 0);
    
    return nuevo_memory_stick;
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
    log_info(logger, "Memory Stick de %d bytes con ID %d agregado a la lista", nuevo_memory_stick->tamanio, nuevo_memory_stick->id_stick);
    pthread_mutex_unlock(&mutex_lista_memory_sticks);

    agregar_bloque_libre_a_lista(nuevo_memory_stick->tamanio);
    log_info(logger, "Tamaño actual de la memoria real: %d bytes", obtener_MEMORIA_REAL_TOTAL());
}

void eliminar_memory_stick_de_lista(int id_stick) {
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    id_buscado = id_stick;
    t_memory_stick* memory_stick = list_remove_by_condition(lista_memory_sticks, _memory_stick_tiene_id);
    pthread_mutex_unlock(&mutex_lista_memory_sticks);

    if (memory_stick != NULL) {
        free(memory_stick);
        log_info(logger, "## Memory Stick con ID %d eliminada de la lista", id_stick);
        log_info(logger, "Tamaño actual de la memoria real: %d bytes", obtener_MEMORIA_REAL_TOTAL());
    }
}

uint32_t obtener_MEMORIA_REAL_TOTAL() {
    uint32_t total = 0;
    pthread_mutex_lock(&mutex_lista_memory_sticks);
    for(int i = 0; i < list_size(lista_memory_sticks); i++) {
        t_memory_stick* ms = list_get(lista_memory_sticks, i);
        total += ms->tamanio;
    }
    pthread_mutex_unlock(&mutex_lista_memory_sticks);
    return total;
}

char* leer_memoria_en_stick(int dir_fisica, int tamanio_a_leer) {
    //return strdup("DATO_MOCK");

    //send_leer_memoria_en_stick(dir_fisica, tamanio_a_leer) .
    //sem_wait(&stick->sem_respuesta) .






    return;
}

char* escribir_memoria_en_stick(int dir_fisica, char* dato_a_guardar) {
    //return strdup("OK_MOCK");

    
    //send_escribir_memoria_en_stick(dir_fisica, dato_a_guardar) .
    //sem_wait(&stick->sem_respuesta) .





    
    return;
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
            log_error(logger, "Compactacion necesaria: se realiza el pedido de desalojo por compactacion al kernel scheduler...");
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
        eliminar_segmento_de_proceso(pid, id_segmento);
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