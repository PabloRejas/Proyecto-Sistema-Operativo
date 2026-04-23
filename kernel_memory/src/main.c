#include "km_inicializar.h"
#include "km_conexiones.h"
#include "km_base.h"

int main(int argc, char *argv[]) {
    inicializar_kernel_memory();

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