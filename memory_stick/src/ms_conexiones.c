#include "ms_base.h"
#include "ms_inicializar.h"
#include <signal.h>

// Atiende mensajes del KM (llega por socket_cliente del MS)
// Puede recibir: OP_LEER, OP_ESCRIBIR, BSOD
void atender_kernel_memory(int socket_km) {
    while (1) {
        Paquete recibido;
        if (!recibir_paquete(socket_km, &recibido)) {
            log_error(logger, "## KM desconectado — cerrando Memory Stick");
            // kill al proceso entero con SIGINT, no raise que va al hilo actual
            kill(getpid(), SIGINT);
            return;
        }

        switch (recibido.operacion) {
            case OP_ESCRIBIR_MEMORY_STICK:
                operacion_escribir(socket_km, &recibido);
                break;
            case OP_LEER_MEMORY_STICK:
                operacion_leer(socket_km, &recibido);
                break;
            case BSOD:
                log_error(logger, "## BSOD recibido — cerrando Memory Stick");
                liberar_paquete(&recibido);
                kill(getpid(), SIGINT);
                return;
            default:
                log_warning(logger, "Operacion desconocida desde KM: %d", recibido.operacion);
                break;
        }
        liberar_paquete(&recibido);
    }
}

// Atiende mensajes de una CPU (llega por el servidor del MS)
// Puede recibir: OP_LEER, OP_ESCRIBIR
void atender_cpu(int socket_cpu) {
    Paquete handshake;
    if (!recibir_paquete(socket_cpu, &handshake)) {
        liberar_conexion(socket_cpu);
        return;
    }

    if (handshake.operacion != HANDSHAKE_CPU) {
        log_warning(logger, "Handshake inesperado: %d", handshake.operacion);
        liberar_paquete(&handshake);
        liberar_conexion(socket_cpu);
        return;
    }

    uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
    log_info(logger, "## CPU %u Conectada", id_cpu);
    liberar_paquete(&handshake);
    enviar_handshake(socket_cpu, HANDSHAKE_OK);

    while (1) {
        Paquete recibido;
        if (!recibir_paquete(socket_cpu, &recibido)) break;

        if (recibido.operacion == CLIENTE_DESCONECTADO) {
            liberar_paquete(&recibido);
            break;
        }

        switch (recibido.operacion) {
            case OP_ESCRIBIR_MEMORY_STICK:
                operacion_escribir(socket_cpu, &recibido);
                break;
            case OP_LEER_MEMORY_STICK:
                operacion_leer(socket_cpu, &recibido);
                break;
            default:
                log_warning(logger, "Operacion desconocida desde CPU: %d", recibido.operacion);
                break;
        }
        liberar_paquete(&recibido);
    }
}


void* thread_atender_cpu(void* arg) {
    int socket = *(int*) arg;
    free(arg);
    atender_cpu(socket);
    liberar_conexion(socket);
    return NULL;
}

void* thread_atender_km(void* arg) {
    int socket = *(int*) arg;
    free(arg);
    atender_kernel_memory(socket);
    return NULL;
}