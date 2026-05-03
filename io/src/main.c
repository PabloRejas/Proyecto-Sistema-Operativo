#include <utils/conexion.h>

int main(int argc, char* argv[]) {

    inicializar_io(argc, argv);

    while(1){
        Paquete* paquete = recibir_paquete(socket_kernel_scheduler);
        if (paquete == NULL) {
            log_error(logger, "Error al recibir paquete. Cerrando conexión...");
            break;
        }
        ejecutar_io(paquete);
        liberar_paquete(paquete);
    }

    return 0;
}
