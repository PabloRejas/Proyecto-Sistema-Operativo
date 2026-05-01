#include "ks_base.h"
#include "ks_colas.h"

t_config *config;
int socket_servidor;
int socket_kernel_memory;


void inicializar_kernel_scheduler(void) {
    // MARCOS: En teoría el archivo de config se obtiene de argv[1]
    config = config_create(argv[1]);
    iniciar_logger("kernel_scheduler.log", "KSched", config);
    inicializar_colas();
    log_info(logger, "iniciando...");
}
