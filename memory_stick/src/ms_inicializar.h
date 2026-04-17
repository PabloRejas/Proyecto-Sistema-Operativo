#ifndef MS_INICIALIZAR_H
#define MS_INICIALIZAR_H

#include <utils/conexion.h>
#include "base.h" //no se si sirve de mucho

typedef struct {
    char * log_level;
    int puerto_escucha;
    int tamaño_stick;
    void *memoria;
}; t_memory_stick_config; // struct que almacenara la info de configuracion


t_memory_stick_config inicializar_memory_stick(char* config_path, char* tamano_arg);
/* los dos valores que se pasar por parámetro son de tipo char ya que vana ser ingresador por
la linea de comandos */

#endif // MS_INICIALIZAR_H