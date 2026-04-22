#include "cpu.h"

CPU cpu = {};

void inicializar_cpu(int argc, char **argv) {

    // Leer argumentos de consola
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Identificador]\n", *argv);
        exit(EXIT_FAILURE);
    }
    cpu.config = iniciar_config(argv[1]);
    cpu.identificador = strtoul(argv[2], NULL, 10);

    // Definir los nombres de los archivos de logs
    const char *log_dir = "logs";
    char log_file[128], log_name[128];
    snprintf(log_file, sizeof(log_file), "%s/cpu%u.log", log_dir, cpu.identificador);
    snprintf(log_name, sizeof(log_name), "cpu%u", cpu.identificador);

    // Para organizar los múltiples archivos log de CPU en un único directorio
    crear_directorio(log_dir);

    iniciar_logger(log_file, log_name, cpu.config);
}
