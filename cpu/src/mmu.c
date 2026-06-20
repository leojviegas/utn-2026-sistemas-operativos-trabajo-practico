#include "../include/mmu.h"
#include <utils/protocolos.h>
#include <utils/sockets.h>
#include <string.h>

// ============================================================
// Traduccion logica → fisica (segmentacion pura)
// ============================================================

bool traducir_direccion(uint32_t dir_logica, int tam_a_leer, t_contexto* contexto, t_log* logger, uint32_t* dir_fisica_final) {
    uint32_t num_segmento          = dir_logica / tam_max_segmento_global;
    uint32_t desplazamiento_segmento = dir_logica % tam_max_segmento_global;

    t_segmento* segmento_encontrado = NULL;
    for (int i = 0; i < list_size(contexto->tabla_segmentos); i++) {
        t_segmento* seg = list_get(contexto->tabla_segmentos, i);
        if (seg->id_segmento == num_segmento) {
            segmento_encontrado = seg;
            break;
        }
    }

    if (segmento_encontrado == NULL) {
        log_error(logger, "MMU: El segmento %u no existe en la tabla", num_segmento);
        return false;
    }

    if ((segmento_encontrado->base + desplazamiento_segmento + tam_a_leer) > segmento_encontrado->limite) {
        log_error(logger, "MMU: Segmentation Fault - dir. logica %u (Seg: %u)", dir_logica, num_segmento);
        return false;
    }

    *dir_fisica_final = segmento_encontrado->base + desplazamiento_segmento;
    log_info(logger, "MMU: Dir. Logica: %u traducida a la Dir. Fisica: %u", dir_logica, *dir_fisica_final);
    return true;
}

// ============================================================
// Cache de conexiones CPU → Memory Stick
// ============================================================

// Busca en el cache o conecta al stick indicado por el fragmento.
// Devuelve el socket_fd listo para usar, o -1 si falla.
int obtener_socket_stick(t_fragmento_stick* fragmento) {
    pthread_mutex_lock(&mutex_lista_sticks);

    // Buscar en cache por id_stick
    for (int i = 0; i < list_size(lista_memory_sticks); i++) {
        t_conexion_stick* c = list_get(lista_memory_sticks, i);
        if (c->id_stick == fragmento->id_stick) {
            int fd = c->socket_fd;
            pthread_mutex_unlock(&mutex_lista_sticks);
            return fd;
        }
    }

    pthread_mutex_unlock(&mutex_lista_sticks);

    // No esta en cache: conectar al stick
    int socket_fd = crear_conexion(logger, "Memory Stick", fragmento->ip, fragmento->puerto);
    if (socket_fd == -1) {
        log_error(logger, "MMU: No se pudo conectar al Memory Stick %d (%s:%s)",
                  fragmento->id_stick, fragmento->ip, fragmento->puerto);
        return -1;
    }

    // Handshake con el stick
    send_mensajeConexion(socket_fd, id_cpu_global);

    // Guardar en cache
    t_conexion_stick* nueva = malloc(sizeof(t_conexion_stick));
    nueva->id_stick  = fragmento->id_stick;
    nueva->ip        = strdup(fragmento->ip);
    nueva->puerto    = strdup(fragmento->puerto);
    nueva->socket_fd = socket_fd;

    pthread_mutex_lock(&mutex_lista_sticks);
    list_add(lista_memory_sticks, nueva);
    pthread_mutex_unlock(&mutex_lista_sticks);

    log_info(logger, "MMU: Conectado al Memory Stick %d (%s:%s)",
             fragmento->id_stick, fragmento->ip, fragmento->puerto);
    return socket_fd;
}

// ============================================================
// Lectura y escritura usando fragmentos de KM
// ============================================================

bool mmu_leer(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* destino, t_contexto* contexto, t_log* logger, int socket_km) {
    uint32_t dir_fisica_global;
    if (!traducir_direccion(dir_logica, tam, contexto, logger, &dir_fisica_global)) {
        return false;
    }

    // Pedir a KM que resuelva la dir. fisica en fragmentos por stick
    if (!send_resolver_direccion_fisica(socket_km, dir_fisica_global, tam)) {
        log_error(logger, "MMU: Error enviando RESOLVER_DIRECCION_FISICA");
        return false;
    }

    t_list* fragmentos = recv_fragmentos_direccion_fisica(socket_km);
    if (fragmentos == NULL || list_size(fragmentos) == 0) {
        log_error(logger, "MMU: KM no pudo resolver dir. fisica %u", dir_fisica_global);
        if (fragmentos) list_destroy_and_destroy_elements(fragmentos, (void(*)(void*))destruir_fragmento_stick);
        return false;
    }

    int offset_buffer = 0;
    bool ok = true;

    for (int i = 0; i < list_size(fragmentos) && ok; i++) {
        t_fragmento_stick* f = list_get(fragmentos, i);

        int fd = obtener_socket_stick(f);
        if (fd == -1) { ok = false; break; }

        if (!send_mem_stick_read(fd, f->offset_local, f->bytes)) { ok = false; break; }
        void* contenido = NULL;
        int bytes_recibidos = 0;
        if (!recv_mem_stick_read_ok(fd, &contenido, &bytes_recibidos)) { ok = false; break; }
        memcpy(destino + offset_buffer, contenido, bytes_recibidos);
        free(contenido);

        offset_buffer += f->bytes;
    }

    list_destroy_and_destroy_elements(fragmentos, (void(*)(void*))destruir_fragmento_stick);

    if (ok) {
        uint32_t valor_leido = 0;
        if (tam <= 4) memcpy(&valor_leido, destino, tam);
        log_info(logger, "PID: %u - Acción: LEER - Dirección Física: %u - Valor: %u", pid, dir_fisica_global, valor_leido);
    }
    return ok;
}

bool mmu_escribir(uint32_t pid, uint32_t dir_logica, uint32_t tam, void* origen, t_contexto* contexto, t_log* logger, int socket_km) {
    uint32_t dir_fisica_global;
    if (!traducir_direccion(dir_logica, tam, contexto, logger, &dir_fisica_global)) {
        return false;
    }

    if (!send_resolver_direccion_fisica(socket_km, dir_fisica_global, tam)) {
        log_error(logger, "MMU: Error enviando RESOLVER_DIRECCION_FISICA");
        return false;
    }

    t_list* fragmentos = recv_fragmentos_direccion_fisica(socket_km);
    if (fragmentos == NULL || list_size(fragmentos) == 0) {
        log_error(logger, "MMU: KM no pudo resolver dir. fisica %u", dir_fisica_global);
        if (fragmentos) list_destroy_and_destroy_elements(fragmentos, (void(*)(void*))destruir_fragmento_stick);
        return false;
    }

    int offset_buffer = 0;
    bool ok = true;

    for (int i = 0; i < list_size(fragmentos) && ok; i++) {
        t_fragmento_stick* f = list_get(fragmentos, i);

        int fd = obtener_socket_stick(f);
        if (fd == -1) { ok = false; break; }

        if (!send_mem_stick_write(fd, f->offset_local, origen + offset_buffer, f->bytes)) { ok = false; break; }
        if (!recv_mem_stick_write_ok(fd)) {
            log_error(logger, "MMU: Error al escribir en Memory Stick %d", f->id_stick);
            ok = false; break;
        }

        offset_buffer += f->bytes;
    }

    list_destroy_and_destroy_elements(fragmentos, (void(*)(void*))destruir_fragmento_stick);

    if (ok) {
        uint32_t valor_escrito = 0;
        if (tam <= 4) memcpy(&valor_escrito, origen, tam);
        log_info(logger, "PID: %u - Acción: ESCRIBIR - Dirección Física: %u - Valor: %u", pid, dir_fisica_global, valor_escrito);
    }
    return ok;
}
