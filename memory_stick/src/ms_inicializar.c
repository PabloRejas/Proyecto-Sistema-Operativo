#include "ms_inicializar.h"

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
    char *log_level = config_get_string_value(config, "LOG_LEVEL");
    char *puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");

    // MARCOS: BUG: nunca inicia el logger. Hay que llamar a la función iniciar_logger()

    t_memory_stick_config * memory_stick = malloc(sizeof(t_memory_stick_config)); /*reservar
    memoria para contener el struct del memory stick me permite tener multiples instacias
    de memory sticks*/

    // MARCOS: Las múltiples instancias en realidad se logran ejecutando
    // bin/memory_stick varias veces. En el código siempre hay uno solo.

    memory_stick->log_level = log_level;
    memory_stick->puerto_escucha = puerto_escucha;

    memory_stick->tamaño_stick = atoi(tamano_arg);
    if(memory_stick->tamaño_stick <= 0){
        printf("El tamaño del stick es inválido.\n");
        free(memory_stick); // libera la memoria reservada pq el stick no sirve
        return NULL;
    }

    if(memory_stick->memoria == NULL){
        printf("No se pude reservar memoria.\n");
        return NULL;
    }
    else {
        memory_stick->memoria = malloc(memory_stick->tamaño_stick);
    }

    config_destroy(config); // libera la memoria del config pq ya no se necesita

    return memory_stick;
}

 void ms_iniciar_servidor( t_memory_stick_config* memory_stick) {
    memory_stick->socket_servidor = iniciar_servidor(memory_stick->puerto_escucha);
    log_info(logger, "Escuchando en puerto %s...", memory_stick->puerto_escucha);
}
