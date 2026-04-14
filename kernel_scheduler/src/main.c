#include <utils/hello.h>
#include "ks_inicializar.h"
#include "ks_conexiones.h"

int main(int argc, char* argv[]) {
    inicializar_kernel_scheduler();

    //conectar con KM
    if (conectar_kernel_memory() != 0) {
        log_error(logger, "No se pudo conectar con KMemory. Abortando.");
        return 1;
    }

    //iniciar servidor para CPU / IO
    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    socket_servidor = iniciar_servidor(puerto);
    log_info(logger, "Escuchando en puerto %s...", puerto);

    while (1) {
        int socket_cliente = esperar_cliente(socket_servidor);
        if (socket_cliente == -1) continue;

        pthread_t thread;
        int *socket_cliente_dinamico = (int*) malloc(sizeof(int));
        *socket_cliente_dinamico = socket_cliente;

        pthread_create(&thread, NULL, thread_atender_cliente, socket_cliente_dinamico);
        pthread_detach(thread);
    }

    log_destroy(logger);
    config_destroy(config);
    return 0;
}
