#include <utils/hello.h>

#include "cpu.h"

int main(int argc, char* argv[]) {

    CPU cpu = {};

    // Leer argumentos de consola
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Identificador]\n", *argv);
        abort();
    }
    char *const config_file = argv[1];
    cpu.id = strtoul(argv[2], NULL, 10);

    // Definir los nombres de los archivos de logs
    const char *log_dir = "logs";
    char log_file[128], log_name[128];
    snprintf(log_file, sizeof(log_file), "%s/cpu%u.log", log_dir, cpu.id);
    snprintf(log_name, sizeof(log_name), "cpu%u", cpu.id);

    // Para organizar los múltiples archivos log de CPU en un único directorio
    crear_directorio(log_dir);

    cpu.conf = config_create(config_file);
    if (!cpu.conf) {
        fprintf(stderr, "Error config_create(\"%s\") (¿No existe el archivo?)\n", config_file);
        abort();
    }
    { // Iniciar logger
        const t_log_level log_level = log_level_from_string(config_get_string_value(cpu.conf, "LOG_LEVEL"));
        logger = log_create(log_file, log_name, true, log_level);
    }


    // ¿Lo borro? xD
    saludar(log_name);

    log_destroy(logger);
    config_destroy(cpu.conf);
    return 0;
}
