#include "ms_base.h"


void enviar_tamanio_memory_stick(int socket, uint32_t tamanio) {

    Paquete paquete;
    // envio el op code de que quiero enviar el tamaño del Memory Stick
    crear_paquete(&paquete, OP_RECIBIR_MEMORIA_MEMORY_STICK);

    // serializa solo el tamaño
    buffer_agregar_uint32(&paquete.payload, tamanio);

    // luego el buffer (ya incluye el tamaño internamente)
    enviar_paquete(socket, &paquete);

    liberar_paquete(&paquete);
}


void operacion_escribir(int socket, Paquete *paquete) {
    log_warning(logger, "operacion_escribir en memory_stick no está implementado");
    return;
    //va tirar Wunused ya que aun no esta implementado
    uint32_t direccion = buffer_leer_uint32(&paquete->payload);
    uint32_t tamanio   = buffer_leer_uint32(&paquete->payload);

    //if (direccion+tamanio >= memory_stick->tamanio)
    // fuera de rango

}
void operacion_leer(int socket, Paquete *paquete) {
    log_warning(logger, "operacion_leer en memory_stick no está implementado");
    return;

    uint32_t direccion = buffer_leer_uint32(&paquete->payload);
    uint32_t tamanio   = buffer_leer_uint32(&paquete->payload);

    //if (direccion+tamanio >= memory_stick->tamanio)
    // fuera de rango

    uint8_t *memoria_de_malloc = NULL;

    // Marcos: PAQUETE o algún opcode nuevo? (creo que no importa el opcode, es una respuesta)
    Paquete respuesta = { .operacion = PAQUETE };
    buffer_agregar(&respuesta.payload, memoria_de_malloc+direccion, tamanio);
    enviar_paquete(socket, &respuesta);
    liberar_paquete(&respuesta);
}
