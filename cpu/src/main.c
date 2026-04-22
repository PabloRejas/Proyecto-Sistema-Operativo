#include <utils/hello.h>

#include "cpu.h"

int main(int argc, char* argv[]) {

    inicializar_cpu(argc, argv);

    cpu.socket_kernel_scheduler =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_SCHEDULER");

    cpu.socket_kernel_memory =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_MEMORY");


    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
