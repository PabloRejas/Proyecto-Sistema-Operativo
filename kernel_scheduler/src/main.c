#include "ks_inicializar.h"
#include "ks_conexiones.h"
#include "ks_proceso.h"
#include "ks_planificador.h"

int main(int argc, char* argv[]) {
    inicializar_kernel_scheduler(argc, argv);
    inicializar_compactacion();

    //conectar con KM
    if (conectar_kernel_memory() != 0) {
        log_error(logger, "No se pudo conectar con KM...");
        return 1;
    }

    cargar_proceso_inicial(argv[2]);
    iniciar_hilo_planificador();
    iniciar_servidor_kernel_scheduler();
    return 0;
    //asi de corto lo dejamos :P
}