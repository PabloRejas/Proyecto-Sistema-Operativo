#include "cpu.h"
#include "cola_interrupciones.h"
#include "mmu.h"

#include <signal.h>

void destruir_cpu(int signal_number) {
    interrupciones_destroy();
    liberar_mmu();

    close(cpu.socket_kernel_scheduler);
    close(cpu.socket_interrupciones);
    close(cpu.socket_kernel_memory);

    free(cpu.segmentos);
    log_destroy(logger);
    config_destroy(cpu.config);
    exit(EXIT_SUCCESS);
}
void inicializar_signals_cpu() {
    struct sigaction act = {
        .sa_handler = destruir_cpu
    };
    if (sigaction(SIGINT, &act, NULL) != 0) {
        log_perror(__FUNCTION__, "sigaction");
        exit(EXIT_FAILURE);
    }
}
