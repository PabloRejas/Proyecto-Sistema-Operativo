#include "ms_base.h"
#include "ms_inicializar.h"
#include <unistd.h>

// mutex para proteger accesos concurrentes a la memoria del stick
static pthread_mutex_t mutex_ms = PTHREAD_MUTEX_INITIALIZER;

void operacion_escribir(int socket, Paquete* paquete) {

    uint32_t direccion = buffer_leer_uint32(&paquete->payload);

    uint32_t tamanio   = buffer_leer_uint32(&paquete->payload);

    void* datos        = malloc(tamanio);

    buffer_leer(&paquete->payload, datos, tamanio);

    // Validar rango
    if (direccion + tamanio > ms_config->tamanio_stick) {
        log_error(logger, "Escritura fuera de rango: dir=%u tam=%u limite=%u",
                  direccion, tamanio, ms_config->tamanio_stick);
        free(datos);

        Paquete respuesta;

        respuesta.operacion = ERR_SEG_FAULT;
        
        crear_buffer(&respuesta.payload);
        enviar_paquete(socket, &respuesta);
        destruir_buffer(&respuesta.payload);
        return;
    }

    // Simular delay de memoria si está configurado
    if (memory_delay > 0) usleep(memory_delay * 1000);

    pthread_mutex_lock(&mutex_ms);
    memcpy((uint8_t*)ms_config->memoria + direccion, datos, tamanio);
    pthread_mutex_unlock(&mutex_ms);

    free(datos);

    log_info(logger, "## Escritura de %u bytes", tamanio);
 
    /* Para que no loguee error de handshake lo dejo comentado
    Paquete respuesta;
    respuesta.operacion = EXITO_ESCRITURA;
    crear_buffer(&respuesta.payload);
    enviar_paquete(socket, &respuesta);
    destruir_buffer(&respuesta.payload);*/
}

void operacion_leer(int socket, Paquete* paquete) {
    uint32_t direccion = buffer_leer_uint32(&paquete->payload);
    uint32_t tamanio   = buffer_leer_uint32(&paquete->payload);

    // Validar rango
    if (direccion + tamanio > ms_config->tamanio_stick) {
        log_error(logger, "Lectura fuera de rango: dir=%u tam=%u limite=%u",
                  direccion, tamanio, ms_config->tamanio_stick);
        Paquete respuesta;
        respuesta.operacion = ERR_SEG_FAULT;
        crear_buffer(&respuesta.payload);
        enviar_paquete(socket, &respuesta);
        destruir_buffer(&respuesta.payload);
        return;
    }

    // Simular delay de memoria
    if (memory_delay > 0) usleep(memory_delay * 1000);

    log_info(logger, "## Lectura de %u bytes", tamanio);

    pthread_mutex_lock(&mutex_ms);
    Paquete respuesta;
    respuesta.operacion = EXITO_LECTURA;
    crear_buffer(&respuesta.payload);
    // Copia directamente del malloc del stick al buffer de respuesta
    buffer_agregar(&respuesta.payload, (uint8_t*)ms_config->memoria + direccion, tamanio);
    pthread_mutex_unlock(&mutex_ms);

    enviar_paquete(socket, &respuesta);
    destruir_buffer(&respuesta.payload);
}