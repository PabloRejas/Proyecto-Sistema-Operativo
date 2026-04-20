#include <utils/hello.h>
#include <utils/conexion.h>

#include "ms_inicializar.h"

int main(int argc, char* argv[]) {


    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Tamaño]\n", *argv);
        exit(EXIT_FAILURE);
    }
    char *const config_path = argv[1];

    // Cambiar esto entre 0 y 1
#if 1
    // Llamadas al código de Coni
    t_memory_stick_config *memory_stick = inicializar_memory_stick(config_path, argv[2]);
    ms_iniciar_servidor(memory_stick);
#else
    // Código de Pablo
    
    t_config* config = config_create(config_path);

    if (config == NULL) {
        fprintf(stderr, "No se pudo cargar el archivo de configuracion\n");
        exit(EXIT_FAILURE);
    }
    char* LOG_LEVEL = config_get_string_value(config, "LOG_LEVEL");

    char* PUERTO_KERNEL_MEMORY= config_get_string_value(config, "PUERTO_KERNEL_MEMORY");

    char* IP_KERNEL_MEMORY= config_get_string_value(config, "IP_KERNEL_MEMORY");

    uint32_t MEMORY_DELAY = config_get_int_value(config, "MEMORY_DELAY");
    

    iniciar_logger("memory_stick.log", "logs memory_stick", config);

    log_info(logger, "Logger creado exitosamente");

    //Implemento la conexion contra el servidor Kernel Memory 

    int fd_cliente = crear_conexion(IP_KERNEL_MEMORY,PUERTO_KERNEL_MEMORY);

    size_t bytes;
    int32_t handshake = 1;
    int32_t result;

    bytes = send(fd_cliente, &handshake, sizeof(int32_t), 0);
    bytes = recv(fd_cliente, &result, sizeof(int32_t), MSG_WAITALL);

    if (result == 0) {
        printf("recibi un mensaje! \n");
        // Handshake OK
    } else {
        printf("error al recibir el handshake \n");
    }
    

    
    

    saludar("memory_stick");
    return 0;

#endif
}
