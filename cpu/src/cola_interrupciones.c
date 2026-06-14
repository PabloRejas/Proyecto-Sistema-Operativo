#include "cpu.h"
#include "cola_interrupciones.h"

t_queue              *interrupciones_pendientes; // type Interrupcion
pthread_mutex_t mutex_interrupciones_pendientes = PTHREAD_MUTEX_INITIALIZER;

void *recibir_interrupciones(void *);

void interrupciones_init() {
    interrupciones_pendientes = queue_create();

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, recibir_interrupciones, NULL) != 0) {
        log_error(logger, "%s: error pthread_create", __FUNCTION__);
        abort();
    }
    pthread_detach(hilo);
}
void interrupciones_destroy() {
    // TODO: queue_destroy_and_destroy_elements???
    queue_destroy(interrupciones_pendientes);
}

Interrupcion *buscar_interrupcion(uint32_t pid) {

    Interrupcion *retorno = NULL;

    pthread_mutex_lock(&mutex_interrupciones_pendientes);
    while (!queue_is_empty(interrupciones_pendientes)) {
        Interrupcion *candidato = queue_pop(interrupciones_pendientes);

        if (candidato->pid != pid) {
            log_debug(logger, "Interrupción descartada: pid=%u tipo=%i",
                      candidato->pid, candidato->tipo);
            free(candidato);
            continue;
        }

        retorno = candidato;
        break;
    }
    pthread_mutex_unlock(&mutex_interrupciones_pendientes);

    return retorno;
}

void *recibir_interrupciones(void *x) {
    while(1) {
        Paquete paq;
        bool ok = recibir_paquete(cpu.socket_interrupciones, &paq);
        if (!ok) {
            log_error(logger, "Socket de Interrupciones desconectado");
            break;
        }

        Interrupcion *interrupcion = malloc(sizeof(*interrupcion));
        interrupcion->pid = buffer_leer_uint32(&paq.payload);
        interrupcion->tipo = paq.operacion;
        liberar_paquete(&paq);

        pthread_mutex_lock(&mutex_interrupciones_pendientes);
        queue_push(interrupciones_pendientes, interrupcion);
        pthread_mutex_unlock(&mutex_interrupciones_pendientes);
    }
    return NULL;
}
