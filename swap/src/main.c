#include <utils/hello.h>
#include <utils/conexion.h>
#include "swap_base.h"

t_config *config;
int socket_kernel_memory;

int main(int argc, char* argv[]) {

    
     // Leer argumentos de consola
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [Archivo Config] \n", *argv);
        exit(EXIT_FAILURE);
    }
    config = iniciar_config(argv[1]);
    iniciar_logger("Swap.log", "Swap", config);

    uint32_t tamanio_bloque = config_get_int_value(config, "BLOCK_SIZE");
    uint32_t tamanio_total_swap= config_get_int_value(config, "SWAP_FILE_SIZE");
    char* path_archivo_swap = config_get_string_value(config, "SWAP_FILE_PATH");
    
    Paquete paquete;
    crear_paquete(&paquete,HANDSHAKE_SWAP);
    buffer_agregar_uint32(&paquete.payload,tamanio_bloque);
    buffer_agregar_uint32(&paquete.payload,tamanio_total_swap);
    socket_kernel_memory = conectar_modulo_con_paquete(&paquete, config, "KERNEL_MEMORY");

    log_info(logger, "## Conectado a Kernel Memory");

    saludar("swap");
    return 0;
}
