#include <utils/hello.h>
#include "cpu.h"
#include "cola_interrupciones.h"

int main(int argc, char* argv[]) {

    inicializar_cpu(argc, argv);

    log_debug(logger, "CPU %u iniciado", cpu.identificador);

    crear_conexiones();

    cpu.pid = recibir_pid();
    solicitar_contexto();

    // Ciclo de la CPU (Fetch/Decode/Execute/Check Interrupt)
    while (1) {
        char *instruccion = cpu_fetch();
        cpu_decode_execute(instruccion);
        free(instruccion);
        log_registros(&cpu.registros);

        if (cpu.syscall_ejecutada) {
            cpu.syscall_ejecutada = false;
            log_debug(logger, "Desalojo por syscall");
            enviar_contexto();
            cpu.pid = recibir_pid();
            solicitar_contexto();
        }
        else
            cpu_check_interrupt();

        usleep(1000*1000);
    }

    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
