#ifndef MS_INICIALIZAR_H
#define MS_INICIALIZAR_H

#include <utils/conexion.h>

typedef struct {
    char*    puerto_escucha;
    uint32_t tamanio_stick;
    void*    memoria;
    int      socket_cliente; // para Kernel Memory
    int      socket_servidor; // para las CPUs
} t_memory_stick_config;

// Variables globales del MS accesibles desde ms_base.c
extern t_memory_stick_config* ms_config;
extern uint32_t memory_delay; // del config: MEMORY_DELAY

t_memory_stick_config* inicializar_memory_stick(char* config_path, char* tamanio);

void ms_iniciar_servidor(t_memory_stick_config* memory_stick);

#endif