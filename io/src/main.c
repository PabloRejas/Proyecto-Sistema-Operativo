#include <utils/conexion.h>
#include "inicializar_io.h"

int main(int argc, char* argv[]) {

    inicializar_io(argc, argv);

    while(1){
        Paquete syscall_io;
        bool ok = recibir_paquete(socket_kernel_scheduler, &syscall_io);
        
        if (!ok) {
           log_error(logger, "KS desconectado. Cerrando...");
           break;
        }

        ejecutar_io(&syscall_io);
        liberar_paquete(&syscall_io);
    }

    return 0;
}
