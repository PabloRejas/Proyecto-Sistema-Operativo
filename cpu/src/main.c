#include <utils/hello.h>

#include "cpu.h"

int main(int argc, char* argv[]) {

    inicializar_cpu(argc, argv);

    cpu.socket_kernel_scheduler =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_SCHEDULER");
    
    enviar_id_cpu(cpu.socket_kernel_scheduler, cpu.identificador);

    cpu.socket_kernel_memory =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_MEMORY");
        
    enviar_id_cpu(cpu.socket_kernel_memory, cpu.identificador);

    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
