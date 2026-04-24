#include "ms_conexiones.h"
#include "ms_inicializar.h"


void asignar_socket_servidor(t_memory_stick_config* memory_stick, int socket_servidor) {
    if (socket_servidor == -1) {
        printf ("Error al iniciar el servidor\n");}

    memory_stick->socket_servidor = socket_servidor;
}


//Pablo: no se si hace falta realmente teniendo conectar modulo, es duda solo xd
void ms_conectar_kernel_memory(t_memory_stick_config* memory_stick) {

    enviar_handshake(memory_stick->socket_cliente, HANDSHAKE_MS);

    op_code handshake_recibido = recibir_handshake(memory_stick->socket_cliente);

    if(handshake_recibido == HANDSHAKE_OK){ //Lucas(23/4): No es KS, deberia ser KM al recibir el OK, ahi lo cambie
        log_info(logger, "Kernel Memory Conectado");
    } else {
        log_error(logger, "Handshake fallo");
    }
}

