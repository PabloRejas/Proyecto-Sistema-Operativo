#include "base.h"

t_log *logger = NULL;

void iniciar_logger(char *log_file, char *log_name, t_config *config) {
    const t_log_level log_level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));
    logger = log_create(log_file, log_name, true, log_level);
    if (!logger) {
        fprintf(stderr, "Error log_create(\"%s\", \"%s\", ...)\n", log_file, log_name);
        exit(EXIT_FAILURE);
    }
}

void crear_directorio(const char *nombre) {
    struct stat st = {0};

    if(stat(nombre, &st) == -1) {

        // ENOENT: No existe el directorio o el archivo.
        if (errno != ENOENT) {
            // El error es otro.
            char *mensaje_error = string_from_format("stat %s", nombre);
            perror(mensaje_error);
            free(mensaje_error);
            abort();
        }

        // No existe el directorio. Crearlo.
        if(mkdir(nombre, 0755) == -1) {
            perror(nombre);
            abort();
        }
    }
}
