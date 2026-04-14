#include "km_base.h"

void atender_cliente(int socket_descriptor) {
    op_code handshake_recibido = recibir_handshake(socket_descriptor);

    switch (handshake_recibido) {
        case HANDSHAKE_CPU:
            log_info(logger, "CPU Conectada");
            break;
        case HANDSHAKE_KS:
            log_info(logger, "Kernel Scheduler Conectado -- FD: %d", socket_descriptor);
            break;
        case HANDSHAKE_MS:
            log_info(logger, "Memory Stick Conectado");
            break;
        case HANDSHAKE_SWAP:
            log_info(logger, "SWAP Conectado");
            break;
        default:
            log_warning(logger, "Handshake desconocido: %d", handshake_recibido);
            liberar_conexion(socket_descriptor);
            return;
    }

    enviar_handshake(socket_descriptor, HANDSHAKE_OK);

    while (1) {
        op_code operacion_recibida = recibir_codigo(socket_descriptor);
        if (operacion_recibida == CLIENTE_DESCONECTADO) break;
        log_info(logger, "Operación recibida: %d", operacion_recibida);
    }
}

void* thread_atender_cliente(void *arg) {
    int socket_cliente = *(int*) arg;
    free(arg);
    atender_cliente(socket_cliente);
    liberar_conexion(socket_cliente);
    return NULL;
}