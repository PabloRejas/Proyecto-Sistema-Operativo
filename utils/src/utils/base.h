#ifndef UTILS_BASE_H_
#define UTILS_BASE_H_

// Librería estándar
#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>


// Commons
#include <commons/config.h>
#include <commons/log.h>
#include <commons/string.h>

/* Con cualquier array cuyo tamaño sea conocido por el compilador se puede usar
 * esta macro (es decir, los arrays que usan solamente corchetes).
 *
 * No sirve para strings de char* (pero sí para char[]) ni cosas reservadas con
 * malloc().
 */
#define TAMANIO_ARRAY_ESTATICO(array) ( sizeof(array) / sizeof(*(array)) )

//Estructura de registros de un Proceso
typedef struct {

    uint32_t pc;

    union {
        uint8_t ax;
        uint32_t eax;
    };
    union {
        uint8_t bx;
        uint32_t ebx;
    };
    union {
        uint8_t cx;
        uint32_t ecx;
    };
    union {
        uint8_t dx;
        uint32_t edx;
    };
    uint32_t si, di;

} Registros;

/*
 * El logger se usa en todos lados. Si no fuera global habría que pasarlo como
 * parámetro a la mayoría de funciones del sistema.
 */
extern t_log *logger;

// Wrapper para config_create. Finaliza con un error si no existe el archivo.
t_config *iniciar_config(char *path_archivo_config);

// Requiere de un config inicializado con iniciar_config para poder leer el LOG_LEVEL
void iniciar_logger(char *log_file, char *log_name, t_config *config);

/* Muy parecida a perror de la librería estándar, pero pasando por el logger.
 *
 * Ejemplo de uso: log_perror("modulo cpu", "malloc");
 * Ejemplo de uso: log_perror("funcion_x",  "send");
 */
void log_perror(const char *donde, const char *llamada);

// Crea un directorio, si es que este no existe. Similar al comando mkdir.
void crear_directorio(const char *nombre);

#endif
