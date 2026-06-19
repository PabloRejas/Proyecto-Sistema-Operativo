#include "km_base.h"

//variables globales (definicion real)
t_config *config;
int socket_servidor;
char *path_base_scripts = NULL;
char* algoritmo_asignacion;
int retardo_instruccion = 0;
int retardo_compactacion = 0;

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
    // se ignora SIGPIPE para que cuando un socket se cierre mientras
    // otro hilo escribe en el, no mate el proceso sino que
    // recibir_paquete/enviar_paquete simplemente retorne error.
    signal(SIGPIPE, SIG_IGN);
    config = config_create("configs/kernel_memory.config");
    iniciar_logger("kernel_memory.log", "KMem", config);
    
    char *enviroment_config = config_get_string_value(config, "ENVIRONMENT");

    char *puerto = config_get_string_value(config, "PUERTO_ESCUCHA");
    // Marcos: TODO: Almacenar el seg_max_size para luego pasárselo a la CPU en el momento del handshake.
    // Marcos: TODO: *TAL VEZ* habría que validar que no se intente crear un segmento de tamaño mayor a SEG_MAX_SIZE ??
    int seg_max_size = config_get_int_value(config, "SEGMENT_MAX_SIZE");
    algoritmo_asignacion = config_get_string_value(config, "ALLOCATION_STRATEGY");
    retardo_instruccion = config_get_int_value(config, "INSTRUCTION_DELAY");
    retardo_compactacion = config_get_int_value(config, "COMPACTION_DELAY");
    puerto_escucha_memory_stick_siguiente = config_get_long_value(config, "PUERTO_ESCUCHA_INICIAL_MEMORY_STICK");

    if(strcmp(enviroment_config, "TEST") == 0) {
        path_base_scripts = strdup(".");
    } else {
        path_base_scripts = strdup(config_get_string_value(config, "SCRIPTS_BASEPATH"));
    }

    log_info(logger, "Configuración cargada: SEGMENT_MAX_SIZE=%u, STRATEGY=%s", seg_max_size, algoritmo_asignacion);
    log_info(logger, "Delays: INSTRUCTION=%d, COMPACTION=%d", retardo_instruccion, retardo_compactacion);

    socket_servidor = iniciar_servidor(puerto);
    log_info(logger, "Escuchando en puerto %s...", puerto);
}


// Inicializa las estructuras de datos globales del Kernel Memory
void inicializar_estructuras(void) {
    procesos = dictionary_create();
    memory_sticks = list_create();
    t_hueco_de_memorias = list_create();
    memoria_total = 0;

    // El bitmap se crea cuando se conecta el Swap y se conoce su tamaño,
    // por eso arranca en NULL y se inicializa en el handshake del Swap.
    bitmap_swap = NULL;
    tamanio_bloque = 0;
    tamanio_swap_total = 0;
}
