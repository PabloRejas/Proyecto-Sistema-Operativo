#include "base.h"

t_log *logger;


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
