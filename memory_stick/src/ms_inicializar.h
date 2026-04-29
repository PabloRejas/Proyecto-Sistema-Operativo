#ifndef MS_INICIALIZAR_H
#define MS_INICIALIZAR_H

#include <utils/conexion.h>

// MARCOS: ¿Por qué no es una variable global?
// tipo:
//extern t_memory_stick_config memory_stick;
typedef struct {
    char * log_level;
    char *puerto_escucha;
    uint32_t tamanio_stick;
    void *memoria;

    int socket_cliente; //para el Kernel Memory
    int socket_servidor; //para las CPUs
} t_memory_stick_config; // struct que almacenara la info de configuracion


t_memory_stick_config *inicializar_memory_stick(char* config_path, char* tamanio);

/* los dos valores que se pasar por parámetro son de tipo char ya que vana ser ingresador por
la linea de comandos */
void ms_iniciar_servidor( t_memory_stick_config* memory_stick);

#endif // MS_INICIALIZAR_H
