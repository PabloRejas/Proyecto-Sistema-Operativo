#include <utils/hello.h>
#include "cpu.h"
#include "cola_interrupciones.h"

int main(int argc, char* argv[]) {
    inicializar_cpu(argc, argv);

    crear_conexiones();

    // Ciclo de la CPU (Fetch/Decode/Execute/Check Interrupt)
    while (1) {
        cpu.pid = recibir_pid();
        solicitar_contexto();

        log_registros(&cpu.registros);
        char *instruccion = cpu_fetch();
        cpu_decode_execute(instruccion);
        free(instruccion);

        cpu_check_interrupt();

        usleep(1000*1000);
    }

    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
