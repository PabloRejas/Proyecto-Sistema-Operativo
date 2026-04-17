#include "inicializar_io.h"

t_config* io_config; 
char* config_path_io;
char* tipo_io;

void inicializar_io()
{
    inicializar_logs();
    inicializar_config();
}

void inicializar_logs()
{
    // No implementado
}

void inicializar_config()
{
    io_config = config_create(config_path_io);
    
    char* LOG_LEVEL = config_get_string_value(io_config, "LOG_LEVEL");
    char* IP_KERNEL_SCHEDULER = config_get_string_value(io_config, "IP_KERNEL_SCHEDULER");
    char* PUERTO_KERNEL_SCHEDULER = config_get_string_value(io_config, "PUERTO_KERNEL_SCHEDULER");

    printf("LOG_LEVEL: %s\n", LOG_LEVEL);
    printf("IP_KERNEL_SCHEDULER: %s\n", IP_KERNEL_SCHEDULER);
    printf("PUERTO_KERNEL_SCHEDULER: %s\n", PUERTO_KERNEL_SCHEDULER);
}