#include "km_base.h"

//variables globales (definicion real)
t_config *config;
int socket_servidor;
char *path_base_scripts = NULL;

/*
Lucas(sugerencia): estilo alineado a como tiene marcos en inicializar_cpu y yo en inicializar_kernel_scheduler xd

void inicializar_kernel_memory(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [Archivo Config]\n", *argv);
        exit(EXIT_FAILURE);
    }
    config = iniciar_config(argv[1]);
    iniciar_logger("kernel_memory.log", "KMem", config);

    etc . . .
*/


void inicializar_kernel_memory(void) {
    char *enviroment_config = config_get_string_value(config, "ENVIRONMENT");
    config = config_create("configs/kernel_memory.config");
    iniciar_logger("kernel_memory.log", "KMem", config);


    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    uint32_t segment_max = config_get_int_value(config, "SEGMENT_MAX_SIZE");
    char *strategy = config_get_string_value(config, "ALLOCATION_STRATEGY");
    int instr_delay = config_get_int_value(config, "INSTRUCTION_DELAY");
    int compact_delay = config_get_int_value(config, "COMPACTION_DELAY");
    
    if(strcmp(enviroment_config, "TEST") == 0) {
        path_base_scripts = '.';
    } else {
        path_base_scripts = ifstrdup(config_get_string_value(config, "SCRIPTS_BASEPATH"));
    }
    path_base_scripts = ifstrdup(config_get_string_value(config, "SCRIPTS_BASEPATH"));

    log_info(logger, "Configuración cargada: SEGMENT_MAX_SIZE=%u, STRATEGY=%s", segment_max, strategy);
    log_info(logger, "Delays: INSTRUCTION=%d, COMPACTION=%d", instr_delay, compact_delay);

    socket_servidor = iniciar_servidor(puerto);
    log_info(logger, "Escuchando en puerto %s...", puerto);
}


// Inicializa las estructuras de datos globales del Kernel Memory
void inicializar_estructuras(void) {
    procesos = dictionary_create();
    memory_sticks = list_create();
    t_hueco_de_memorias = list_create();
    memoria_total = 0;
}