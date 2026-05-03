#include <utils/hello.h>
#include <utils/conexion.h>
#include "swap_base.h"
t_config *config;
int socket_kernel_scheduler;

int main(int argc, char* argv[]) {

    
     // Leer argumentos de consola
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [Archivo Config] \n", *argv);
        exit(EXIT_FAILURE);
    }
    config = iniciar_config(argv[1]);
    iniciar_logger("swap.log", "SWAP", config);

    socket_kernel_scheduler = conectar_modulo(HANDSHAKE_SWAP, config, "KERNEL_MEMORY");

    log_info(logger, "## Conectado a Kernel Memory");

    saludar("swap");
    return 0;
}
