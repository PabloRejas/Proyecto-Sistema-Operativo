#include <utils/hello.h>
#include "cpu.h"
#include "mmu.h"

int main(int argc, char* argv[]) {

    inicializar_cpu(argc, argv);

    log_debug(logger, "CPU %u iniciado", cpu.identificador);

    crear_conexiones();

    recibir_pid();
    solicitar_contexto();

    // Ciclo de la CPU (Fetch/Decode/Execute/Check Interrupt)
    while (1) {
        cpu.estado = CPU_ESTADO_NORMAL;
        char *instruccion = cpu_fetch();
        cpu_decode_execute(instruccion);
        free(instruccion);
        log_registros(&cpu.registros);

        switch (cpu.estado) {
            default:
            case CPU_ESTADO_NORMAL:
                cpu_check_interrupt();
                break;
            case CPU_SYSCALL_EJECUTADA:
                log_debug(logger, "Desalojo por syscall");
                enviar_contexto();
                recibir_pid();
                solicitar_contexto();
                break;
            case CPU_SEG_FAULT_DETECTADO:
                mmu_manejar_segfault();
        }

        usleep(cpu.tiempo_usleep);
    }

    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
