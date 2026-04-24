#include "ms_inicializar.h"


//variables globales (definicion real)
t_config *config;

/* puse muchos prinf para manejar errores pero pienso que quizas es mas adecuado manejarlos
con logs*/

t_memory_stick_config *inicializar_memory_stick(char* config_path, char* tamano_arg){
    t_config* config = config_create(config_path);
    
    if(config==NULL){
        printf("Error al leer el archivo de configuración desde %s\n", config_path);
        return NULL; /* si no puede leer el archivo de configuracion devuelve la estructura
        de datos vacia */
    }
    // leer archivo de configuracion
    //
    // MARCOS: el log level para qué se va a usar después de que el logger se
    //         inicie? yo lo borraría
    char *log_level = config_get_string_value(config, "LOG_LEVEL");
    char *puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    // MARCOS: BUGFIX: nunca iniciaba el logger
    iniciar_logger("memory_stick.log", "Memory Stick", config);

    t_memory_stick_config * memory_stick = malloc(sizeof(t_memory_stick_config)); /*reservar
    memoria para contener el struct del memory stick me permite tener multiples instacias
    de memory sticks*/

    // MARCOS: Las múltiples instancias en realidad se logran ejecutando
    // bin/memory_stick varias veces. En el código siempre hay uno solo.

    memory_stick->log_level = log_level;
    // MARCOS: liberar el config con config_destroy borra sus strings, entonces
    // tengo que hacer una copia de puerto_escucha para poder usarla después.
    //
    // Otra solución es liberar el config antes de terminar el programa (o sea
    // al final de todo)
    if (puerto_escucha == NULL) {
        log_error(logger, "puerto_escucha == NULL");
        exit(EXIT_FAILURE);
    }
    memory_stick->puerto_escucha = strdup(puerto_escucha);

    memory_stick->tamanio_stick = atoi(tamano_arg);
    if(memory_stick->tamanio_stick <= 0){
        printf("El tamaño del stick es inválido.\n");
        free(memory_stick); // libera la memoria reservada pq el stick no sirve
        return NULL;
    }

    // MARCOS: Esto no va al revés? //Lucas(23/4): ahi lo cambie de lugar pd: cuidado con las ñ xd
    memory_stick->memoria = malloc(memory_stick->tamanio_stick);
    if(memory_stick->memoria == NULL){
        log_error(logger,"No se pudo reservar memoria");
        free(memory_stick);
        return NULL;
    }

    config_destroy(config); // libera la memoria del config pq ya no se necesita

    return memory_stick;
}

 void ms_iniciar_servidor( t_memory_stick_config* memory_stick) {
    memory_stick->socket_servidor = iniciar_servidor(memory_stick->puerto_escucha);
    log_info(logger, "Escuchando en puerto %s...", memory_stick->puerto_escucha);
}
