#include "ks_base.h"

t_config *config;
int socket_servidor;
int socket_kernel_memory;

/*t_proceso* crear_proceso(uint32_t pid) {
    t_proceso *p = (t_proceso*) malloc(sizeof(t_proceso)); 
    p->pid = pid;
    p->estado = 0;
    return p;
}*/ //andaba testeando, igual esto corresponde al CHeckpoint 2

void inicializar_kernel_scheduler(void) {
    // MARCOS: En teoría el archivo de config se obtiene de argv[1]
    config = config_create("configs/kernel_scheduler.config");
    iniciar_logger("kernel_scheduler.log", "KSched", config);
    log_info(logger, "Iniciando...");
}
