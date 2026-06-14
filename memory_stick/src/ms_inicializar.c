
#include "ms_inicializar.h"

// Variables globales (definicion real)
t_config* config;
t_memory_stick_config* ms_config = NULL;
uint32_t memory_delay = 0;

t_memory_stick_config* inicializar_memory_stick(char* config_path, char* tamano_arg) {
    config = config_create(config_path);
    if (config == NULL) {
        fprintf(stderr, "Error al leer el archivo de configuración desde %s\n", config_path);
        exit(EXIT_FAILURE);
    }

    iniciar_logger("memory_stick.log", "Memory Stick", config);

    // Leer valores del config y guardarlos en variables
    // (mismo patron que kernel memory)
    char* puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    memory_delay = config_get_int_value(config, "MEMORY_DELAY");

    if (puerto_escucha == NULL) {
        log_error(logger, "PUERTO_ESCUCHA no encontrado en config");
        exit(EXIT_FAILURE);
    }

    t_memory_stick_config* memory_stick = malloc(sizeof(t_memory_stick_config));
    if (memory_stick == NULL) {
        log_error(logger, "No se pudo reservar memoria para la config del MS");
        exit(EXIT_FAILURE);
    }

    // strdup porque config_destroy invalida los punteros del config
    memory_stick->puerto_escucha = strdup(puerto_escucha);

    memory_stick->tamanio_stick = (uint32_t) atoi(tamano_arg);
    if (memory_stick->tamanio_stick == 0) {
        
        log_error(logger, "Tamaño del stick inválido: %s", tamano_arg);

        free(memory_stick->puerto_escucha);
        free(memory_stick);
        exit(EXIT_FAILURE);
    }

    memory_stick->memoria = malloc(memory_stick->tamanio_stick);
    if (memory_stick->memoria == NULL) {
        log_error(logger, "No se pudo reservar memoria del stick (%u bytes)", memory_stick->tamanio_stick);
        free(memory_stick->puerto_escucha);
        free(memory_stick);
        exit(EXIT_FAILURE);
    }

    // Inicializar la memoria en 0 para evitar leer basura
    memset(memory_stick->memoria, 0, memory_stick->tamanio_stick);

    memory_stick->socket_cliente  = -1;
    memory_stick->socket_servidor = -1;

    // Asignar a la global para que ms_base.c pueda accederla
    ms_config = memory_stick;

    log_info(logger, "Memory Stick inicializado - Tamaño: %u bytes - Puerto: %s",
             memory_stick->tamanio_stick, memory_stick->puerto_escucha);

    return memory_stick;
}

void ms_iniciar_servidor(t_memory_stick_config* memory_stick) {
    memory_stick->socket_servidor = iniciar_servidor(memory_stick->puerto_escucha);
    log_info(logger, "Escuchando en puerto %s...", memory_stick->puerto_escucha);
}