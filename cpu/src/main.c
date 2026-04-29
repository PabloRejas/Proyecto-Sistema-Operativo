#include <utils/hello.h>

#include "cpu.h"

int main(int argc, char* argv[]) {

    inicializar_cpu(argc, argv);


    Paquete handshake = { .operacion = HANDSHAKE_CPU };
    buffer_agregar_uint32(&handshake.payload, cpu.identificador);

    cpu.socket_kernel_scheduler =
        conectar_modulo_con_paquete(&handshake, cpu.config, "KERNEL_SCHEDULER");
    
    cpu.socket_kernel_memory =
        conectar_modulo_con_paquete(&handshake, cpu.config, "KERNEL_MEMORY");

    liberar_paquete(&handshake);

    // PROOF OF CONCEPT ciclo de la CPU

    // Dejo esta parte afuera del while porque todavía no está terminada
    cpu.pid = 1; //recibir_pid();
    solicitar_contexto();

    while (1) {
        log_registros(&cpu.registros);
        char *instruccion = cpu_fetch();
        cpu_decode_execute(instruccion);
        free(instruccion);
        /*
         * TODO: check interrupt
         *      interrupcion = check_interrupt(socket_kernel_scheduler);
         *      if (pcb.pid == interrupcion.pid) // Algo así?
         *          atender();
         */

        usleep(2000*1000);
    }

    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
