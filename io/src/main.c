#include <utils/conexion.h>

t_config *config;
int socket_kernel_scheduler;

int main(int argc, char* argv[]) {

    inicializar_io(argc, argv);

    log_info(logger, "## Conectado a Kernel Scheduler");

    return 0;
}
