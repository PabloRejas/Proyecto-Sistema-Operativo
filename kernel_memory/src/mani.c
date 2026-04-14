/* 
========================================================
LUCAS: Voy a probar otra opcion, teniendo en cuenta lo de la Guia 
y los consejos de los ayudantes de catedra de hacer nodukaruzacion
Osea separar el código por responsabilidades xd

igualmente te lo  dejo comentado por si cambiamos de idea, o falla  algo
======================================================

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

    uint32_t IP_KERNEL_MEMORY= config_get_int_value(config, "IP_KERNEL_MEMORY");

    uint32_t SEGMENT_MAX_SIZE = config_get_int_value(config, "SEGMENT_MAX_SIZE");

    char* ALLOCATION_STRATEGY = config_get_string_value(config, "ALLOCATION_STRATEGY");

    uint32_t INSTRUCTION_DELAY = config_get_int_value(config, "INSTRUCTION_DELAY");

    uint32_t COMPACTION_DELAY = config_get_int_value(config, "COMPACTION_DELAY");

    char* SCRIPTS_BASEPATH = config_get_string_value(config, "SCRIPTS_BASEPATH");
    
    

    iniciar_logger("kernel_memory.log", "logs kernel_memory", config);
    
    
    log_info(logger, "Logger creado exitosamente");
    
    //MODULO KERNEL MEMORY ES EL SERVIDOR, ESPERA CONEXIONES DE KERNEL SCHEDULER, CPU, MEMORY STICK Y SWAP
  // IMPLEMENTACION DE LA CONEXION CON EL MODULO MEMORY STICK , DESPUES SE DEBE IMPLEMENTAR PARA LSO DEMAS CLIENTES DE FORMA CONCURRENTE(MULTIHILO)

    u_int32_t fd_server_kernel_memory = iniciar_servidor(PUERTO_ESCUCHA);

  
    if (fd_server_kernel_memory == -1) {
            log_error(logger, "Error al iniciar el servidor");
            exit(EXIT_FAILURE);
    }

    //Espero al cliente
    u_int32_t fd_cliente_memory_stick = esperar_cliente(fd_server_kernel_memory);
    

    //recibo el valor de handshake del cliente (implementacion sacada de la guia de SOCKETS)
    size_t bytes;

    int32_t handshake;
    int32_t resultOk = 0;
    int32_t resultError = -1;

    bytes = recv(fd_cliente_memory_stick, &handshake, sizeof(int32_t), MSG_WAITALL);
    if (handshake == 1) {

        printf("llego el valor del handshake al servidor\n");

        bytes = send(fd_cliente_memory_stick, &resultOk, sizeof(int32_t), 0);
    } else {
        bytes = send(fd_cliente_memory_stick, &resultError, sizeof(int32_t), 0);
    }
      
    log_info(logger, "Conexiòn creada con el Memory Stick exitosamente");
   


    log_destroy(logger);
    config_destroy(config);
    saludar("kernel_memory");
    return 0;
}

*/