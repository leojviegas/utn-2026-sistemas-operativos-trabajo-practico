#include "fragmento_stick.h"

static void fragmento_stick_destruir_impl(t_fragmento_stick* self) {
    if (self == NULL) return;
    free(self->ip);
    free(self->puerto);
    free(self);
}

void destruir_fragmento_stick(void* fragmento) {
    fragmento_stick_destruir_impl((t_fragmento_stick*)fragmento);
}

t_fragmento_stick* crear_fragmento_stick(int id_stick, char* ip, char* puerto, int offset_local, int bytes) {
    t_fragmento_stick* f = malloc(sizeof(t_fragmento_stick));
    if (f == NULL) return NULL;

    f->id_stick     = id_stick;
    f->ip           = strdup(ip);
    f->puerto       = strdup(puerto);
    f->offset_local = offset_local;
    f->bytes        = bytes;
    f->destruir     = fragmento_stick_destruir_impl;

    return f;
}
