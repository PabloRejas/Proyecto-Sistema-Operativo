#include <utils/hello.h>
#include <utils/conexion.h>
#include "kernel_memory.h"

int main(int argc, char* argv[]) {



    // Leer argumentos de consola (se debe recibir el archivo de configuracion)
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [Archivo Config] \n", argv[0]);
        exit(EXIT_FAILURE);
    }
    char *const config_path = argv[1];

    
    t_config* config = config_create(config_path);
    
    if (config == NULL) {
        fprintf(stderr, "No se pudo cargar el archivo de configuracion\n");
        exit(EXIT_FAILURE);
    }
    char* LOG_LEVEL = config_get_string_value(config, "LOG_LEVEL");

    char* PUERTO_ESCUCHA = config_get_string_value(config, "PUERTO_ESCUCHA");

    uint32_t SEGMENT_MAX_SIZE = config_get_int_value(config, "SEGMENT_MAX_SIZE");

    char* ALLOCATION_STRATEGY = config_get_string_value(config, "ALLOCATION_STRATEGY");

    uint32_t INSTRUCTION_DELAY = config_get_int_value(config, "INSTRUCTION_DELAY");

    uint32_t COMPACTION_DELAY = config_get_int_value(config, "COMPACTION_DELAY");

    char* SCRIPTS_BASEPATH = config_get_string_value(config, "SCRIPTS_BASEPATH");

    

    iniciar_logger("kernel_memory.log", "logs kernel_memory", config);
    
    
    log_info(logger, "Logger creado exitosamente", "INFO");
    
    // u_int32_t server_kernel_memory = iniciar_servidor(PUERTO_ESCUCHA,log_file,"Servidor kernel_memory iniciado");

    log_destroy(logger);
    config_destroy(config);
    saludar("kernel_memory");
    return 0;
}
