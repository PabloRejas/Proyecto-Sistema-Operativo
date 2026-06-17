#include <utils/conexion.h>
#include "swap_base.h"

t_config *config;
int socket_kernel_memory;

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [Archivo Config]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    config = iniciar_config(argv[1]);
    iniciar_logger("Swap.log", "Swap", config);

    tamanio_bloque = config_get_int_value(config, "BLOCK_SIZE");
    tamanio_total  = config_get_int_value(config, "SWAP_FILE_SIZE");
    char* path_archivo_swap = config_get_string_value(config, "SWAP_FILE_PATH");

    log_info(logger, "Configuración: BLOCK_SIZE=%u SWAP_FILE_SIZE=%u PATH=%s",
             tamanio_bloque, tamanio_total, path_archivo_swap);

    archivo_swap = fopen(path_archivo_swap, "w+b");
    if (archivo_swap == NULL) {
        log_error(logger, "No se pudo abrir el archivo de swap en: %s", path_archivo_swap);
        exit(EXIT_FAILURE);
    }

    // Reservar espacio en el archivo
    fseek(archivo_swap, tamanio_total - 1, SEEK_SET);
    fputc('\0', archivo_swap);
    fflush(archivo_swap);
    
    // Conectar al KM mandando tamaño de bloque y total
    Paquete paquete;
    crear_paquete(&paquete, HANDSHAKE_SWAP);
    buffer_agregar_uint32(&paquete.payload, tamanio_bloque);
    buffer_agregar_uint32(&paquete.payload, tamanio_total);
    socket_kernel_memory = conectar_modulo_con_paquete(&paquete, config, "KERNEL_MEMORY");

    log_info(logger, "## Conectado a Kernel Memory");

    // Loop principal — atiende operaciones del KM
    atender_kernel_memory(socket_kernel_memory);

    // Limpieza (solo llega aca si atender_kernel_memory retorna, ej: BSOD o desconexion)
    fclose(archivo_swap);
    log_destroy(logger);
    config_destroy(config);

    return 0;
}