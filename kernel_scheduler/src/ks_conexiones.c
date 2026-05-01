#include "ks_base.h"

// ---------------------- CONECTAR A KM COMO CLIENTE -----------------------
int conectar_kernel_memory(void) {
    char *ip = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char *puerto = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");

    log_info(logger, "Conectando con Kernel Memory en %s:%s...", ip, puerto);

    socket_kernel_memory = crear_conexion(ip, puerto);

    // MARCOS: Esto es código muerto (ver el resultado de la llamada a socket en crear_conexion)
    if (socket_kernel_memory == -1) {
        log_error(logger, "Error conectando con KMemory"); //Prefieren KM o KMemory?? Por si se marean con KS jaja
        return -1;
    }

    enviar_handshake(socket_kernel_memory, HANDSHAKE_KS);
    op_code respuesta = recibir_handshake(socket_kernel_memory);

    if (respuesta == HANDSHAKE_OK) {
        log_info(logger, "Handshake OK con KMemory");
        return 0;
    }

    log_error(logger, "Handshake fallido con KMemory");
    return -1;
}

// --------- ATENDER CLIENTE COMO SERVIDOR ------------------------------------------------
void atender_cliente(int socket_descriptor) {
    Paquete handshake;
    recibir_paquete(socket_descriptor, &handshake);

    switch (handshake.operacion) {
        case HANDSHAKE_CPU:
            uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
            log_info(logger, "CPU ID: %d Conectada", id_cpu);
            break;
        case HANDSHAKE_IO:
            log_info(logger, "IO Conectada");
            break;
        default:
            log_warning(logger, "Handshake desconocido: %d", handshake.operacion);
            liberar_paquete(&handshake);
            liberar_conexion(socket_descriptor);
            return;
    }
    liberar_paquete(&handshake);

    enviar_handshake(socket_descriptor, HANDSHAKE_OK);

    while (1) {
        Paquete paquete;
        bool ok = recibir_paquete(socket_descriptor, &paquete);
        if (!ok) break;// cliente desconectado
    
        log_info(logger, "Operación recibida: %d", paquete.operacion);
    
        liberar_paquete(&paquete);
    }
}

void* thread_atender_cliente(void *arg) {
    int socket_cliente = *(int*) arg;
    free(arg);
    atender_cliente(socket_cliente);
    liberar_conexion(socket_cliente);
    return NULL;
}
