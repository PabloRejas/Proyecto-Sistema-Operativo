#include <utils/hello.h>
#include <utils/conexion.h>

#include "cpu.h"

int main(int argc, char* argv[]) {

    CPU cpu = {};

    // Leer argumentos de consola
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Identificador]\n", *argv);
        exit(EXIT_FAILURE);
    }
    char *const config_file = argv[1];
    cpu.identificador = strtoul(argv[2], NULL, 10);

    // Definir los nombres de los archivos de logs
    const char *log_dir = "logs";
    char log_file[128], log_name[128];
    snprintf(log_file, sizeof(log_file), "%s/cpu%u.log", log_dir, cpu.identificador);
    snprintf(log_name, sizeof(log_name), "cpu%u", cpu.identificador);

    // Para organizar los múltiples archivos log de CPU en un único directorio
    crear_directorio(log_dir);

    cpu.config = config_create(config_file);
    if (!cpu.config) {
        fprintf(stderr, "Error config_create(\"%s\") (¿No existe el archivo?)\n", config_file);
        exit(EXIT_FAILURE);
    }
    iniciar_logger(log_file, log_name, cpu.config);
    log_debug(logger, "El logger funciona");

    { // TEST: Intentar conectarse a Kernel Scheduler
        const char *ip = config_get_string_value(cpu.config, "IP_KERNEL_SCHEDULER");
        const char *puerto = config_get_string_value(cpu.config, "PUERTO_KERNEL_SCHEDULER");
        cpu.socket_kernel_scheduler = crear_conexion(ip, puerto);
    }

    // ¿Lo borro? xD
    saludar(log_name);

    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
