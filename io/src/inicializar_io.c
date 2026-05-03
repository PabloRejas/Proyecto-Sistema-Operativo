#include "inicializar_io.h"
#include "io.h"

t_config* io_config;
int socket_kernel_scheduler;
char* tipo_io;
void (*ejecutar_io)(Paquete*) = NULL;

void inicializar_io(int argc, char **argv)
{
    // Leer argumentos de consola
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Tipo]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Inicializar configuracion (Utils/base.c)
    io_config = iniciar_config(argv[1]);

    // Inicializar logger (Utils/base.c)
    iniciar_logger("io.log", "IO", io_config);

    tipo_io = argv[2];
    if (strcmp(tipo_io, "STDIN") == 0)
        ejecutar_io = io_stdin;
    else if (strcmp(tipo_io, "STDOUT") == 0)
        ejecutar_io = io_stdout;
    else if (strcmp(tipo_io, "SLEEP") == 0)
        ejecutar_io = io_sleep;
    else {
        log_error(logger, "Tipo de IO desconocido: %s", tipo_io);
        exit(EXIT_FAILURE);
    }
    socket_kernel_scheduler = conectar_modulo(HANDSHAKE_IO, io_config, "KERNEL_SCHEDULER");
    log_info(logger, "## Conectado a Kernel Scheduler");
}