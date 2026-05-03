#include "ms_base.h"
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


static bool handshake_inicial(int cliente) {
    Paquete handshake;
    bool ok = recibir_paquete(cliente, &handshake);
    if (!ok)
        return false;

    switch(handshake.operacion) {
        case HANDSHAKE_CPU: {
            uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
            log_info(logger, "## CPU %d Conectada", id_cpu);
                            }
            return true;
        default:
            return false;
    }
}
void *atender_cliente(void *arg) {
    int cliente = *(int*)arg;
    free(arg);

    if (!handshake_inicial(cliente))
        goto cerrar_conexion;

    while (1) {
        Paquete paquete;
        bool ok = recibir_paquete(cliente, &paquete);
        if (!ok)
            break;

        switch (paquete.operacion) {
            case OP_ESCRIBIR_MEMORY_STICK:
                operacion_escribir(cliente, &paquete);
                break;
            case OP_LEER_MEMORY_STICK:
                operacion_leer(cliente, &paquete);
                break;
            default:
                break;
        }
    }

cerrar_conexion:
    close(cliente);
    return NULL;
}
