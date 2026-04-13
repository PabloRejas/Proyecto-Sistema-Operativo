#include "cpu.h"

int conectar_modulo_a_cpu(t_config *restrict config, char *restrict ip_key, char *restrict puerto_key) {
    const char *ip = config_get_string_value(config, ip_key);
    const char *puerto = config_get_string_value(config, puerto_key);

    int socket = crear_conexion(ip, puerto);

    enviar_handshake(socket, HANDSHAKE_CPU);

    op_code respuesta = recibir_handshake(socket);
    if (respuesta != HANDSHAKE_OK) {
        log_error(logger, "El handshake falló. opcode de respuesta numérica: %i", respuesta);
        exit(EXIT_FAILURE);
    }

    return socket;
}
