#include "ms_base.h"
#include "ms_inicializar.h"

// Atiende un cliente conectado (puede ser CPU o KM)
void atender_cliente_ms(int socket_descriptor) {
    // Handshake inicial para identificar quien se conecta
    Paquete handshake;
    if (!recibir_paquete(socket_descriptor, &handshake)) {
        liberar_conexion(socket_descriptor);
        return;
    }

    switch (handshake.operacion) {
        case HANDSHAKE_CPU: {
            uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);

            log_info(logger, "## CPU %u Conectada", id_cpu); // log obligatorio
            break;
        }
        case HANDSHAKE_KM:
            log_info(logger, "## Kernel Memory Conectado");
            break;
            
        default:
            log_warning(logger, "Handshake desconocido: %d", handshake.operacion);
            liberar_paquete(&handshake);
            liberar_conexion(socket_descriptor);
            return;
    }

    liberar_paquete(&handshake);
    enviar_handshake(socket_descriptor, HANDSHAKE_OK);

    // Loop de atencion de operaciones
    while (1) {
        Paquete recibido;
        if (!recibir_paquete(socket_descriptor, &recibido)) break;

        if (recibido.operacion == CLIENTE_DESCONECTADO) {
            liberar_paquete(&recibido);
            break;
        }

        switch (recibido.operacion) {
            case OP_ESCRIBIR_MEMORY_STICK:
                operacion_escribir(socket_descriptor, &recibido);
                break;
            case OP_LEER_MEMORY_STICK:
                operacion_leer(socket_descriptor, &recibido);
                break;
            default:
                log_warning(logger, "Operación desconocida en MS: %d", recibido.operacion);
                break;
        }

        liberar_paquete(&recibido);
    }
}

void* thread_atender_cliente_ms(void* arg) {
    int socket = *(int*) arg;
    free(arg);
    atender_cliente_ms(socket);
    liberar_conexion(socket);
    return NULL;
}