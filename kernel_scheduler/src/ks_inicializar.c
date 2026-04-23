#include "ks_base.h"
#include "ks_colas.h"

t_config *config;
int socket_servidor;
int socket_kernel_memory;


void inicializar_kernel_scheduler(void) {
    // MARCOS: En teoría el archivo de config se obtiene de argv[1]
    config = config_create("configs/kernel_scheduler.config");
    iniciar_logger("kernel_scheduler.log", "KSched", config);
    log_info(logger, "Iniciando...");
    inicializar_colas();
    log_info(logger, "iniciando..");
}
