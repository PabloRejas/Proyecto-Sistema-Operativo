#include <utils/hello.h>

#include "cpu.h"

int main(int argc, char* argv[]) {

    inicializar_cpu(argc, argv);

    cpu.socket_kernel_scheduler =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_SCHEDULER");
    
    enviar_identificador(cpu.socket_kernel_scheduler);

    cpu.socket_kernel_memory =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_MEMORY");
        
    enviar_identificador(cpu.socket_kernel_memory);

    // PROOF OF CONCEPT ciclo de la CPU
    uint32_t pid = recibir_pid();
    solicitar_contexto(pid);
    char *instruccion = cpu_fetch(pid);
    cpu_decode_execute(instruccion);
    free(instruccion);
    /*
     * TODO: check interrupt
     *      interrupcion = check_interrupt(socket_kernel_scheduler);
     *      if (pcb.pid == interrupcion.pid) // Algo así?
     *          atender();
     */

    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
