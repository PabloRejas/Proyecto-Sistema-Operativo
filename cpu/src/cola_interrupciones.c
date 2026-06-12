#include "cola_interrupciones.h"

t_queue              *interrupciones_pendientes; // type Interrupcion
pthread_mutex_t mutex_interrupciones_pendientes = PTHREAD_MUTEX_INITIALIZER;

void *recibir_interrupciones(void *);

void interrupciones_init(CPU *cpu) {
    interrupciones_pendientes = queue_create();

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, recibir_interrupciones, cpu) != 0) {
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

    static Interrupcion interrupcion;

    Interrupcion *retorno = NULL;

    pthread_mutex_lock(&mutex_interrupciones_pendientes);
    while (!queue_is_empty(interrupciones_pendientes)) {
        interrupcion = *(Interrupcion*)queue_pop(interrupciones_pendientes);

        if (interrupcion.pid != pid)
            // Se descarta la interrupción
            continue;

        retorno = &interrupcion;
        break;
    }
    pthread_mutex_unlock(&mutex_interrupciones_pendientes);

    return retorno;
}

void *recibir_interrupciones(void *x) {
    CPU *cpu = x;

    // CPU se conectará a un server de interrupciones "hosteado" por KS
    int socket_interrupciones;
    {
        Paquete handshake = { .operacion = HANDSHAKE_CPU_INTERRUPCIONES };
        buffer_agregar_uint32(&handshake.payload, cpu->identificador);
        socket_interrupciones =
            conectar_modulo_con_paquete(&handshake, cpu->config, "KERNEL_SCHEDULER");

        // CPU_INTERRUPCIONES
    }

    while(1) {
        Paquete paq;
        bool ok = recibir_paquete(socket_interrupciones, &paq);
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
