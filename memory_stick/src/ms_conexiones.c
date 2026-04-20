#include "ms_conexiones.h"
#include "ms_inicializar.h"


void asignar_socket_servidor(t_memory_stick_config* memory_stick, int socket_servidor) {
    if (socket_servidor == -1) {
        printf ("Error al iniciar el servidor\n");}

    memory_stick->socket_servidor = socket_servidor;
}

void ms_conectar_kernel_memory(t_memory_stick_config* memory_stick) {

    void enviar_handshake(memory_stick->socket_servidor /*, y aca?*/);

    op_code handshake_recibido = recibir_handshake(memory_stick->socket_servidor);

    if(handshake_recibido == HANDSHAKE_KS){
        log_info(logger, "Kernel Scheduler Conectado");
    }
}

