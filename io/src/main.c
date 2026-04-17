#include <utils/conexion.h>

t_config *config;
int socket_kernel_scheduler;

int main(int argc, char* argv[]) {

    // Leer argumentos de consola
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Tipo]\n", *argv);
        exit(EXIT_FAILURE);
    }
    config = iniciar_config(argv[1]);
    iniciar_logger("io.log", "IO", config);

    socket_kernel_scheduler = conectar_modulo(HANDSHAKE_IO, config, "KERNEL_SCHEDULER");

    log_info(logger, "## Conectado a Kernel Scheduler");

    return 0;
}
