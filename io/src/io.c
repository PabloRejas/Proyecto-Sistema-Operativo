 #include "io.h"

void io_stdin(Paquete *paquete){
    //Logs obligatorios
    //Inicio de IO: “## PID: <PID> - Inicio de IO”
    //Fin de IO: “## PID: <PID> - Fin de IO”
    //Solo para STDIN: “## PID: <PID> - Ingrese <CANTIDAD A LEER> caracteres:”

    return;
}
void io_stdout(Paquete *paquete){
    //Logs obligatorios
    //Inicio de IO: “## PID: <PID> - Inicio de IO”
    //Fin de IO: “## PID: <PID> - Fin de IO”
    //Solo para STDOUT: “## PID: <PID> - <CONTENIDO A IMPRIMIR>”

    return;
}
void io_sleep(Paquete *paquete){
    //Leer PID del buffer
    uint32_t pid = buffer_leer_uint32(&paquete->payload);

    //Leer tiempo del buffer
    uint32_t tiempo = buffer_leer_uint32(&paquete->payload);

    // Loggear inicio de IO
    log_trace(logger, "## PID: %d - Inicio de IO", pid);
    
    //Loggear inicio
    log_trace(logger, "## PID: %d - Haciendo sleep por %d milisegundos.", pid, tiempo);
    
    //Ejecutar usleep (Se multiplica por 1000 para convertir a microsegundos)
    usleep(tiempo * 1000);
    
    //Loggear fin
    log_trace(logger, "## PID: %d - Fin de IO", pid);
    
    //Enviar respuesta al KS con IO_FINALIZADA
    contestar_finalizacion_io();

    return;
}

static void contestar_finalizacion_io() {
    Paquete resultado_io;
    crear_paquete(&resultado_io, IO_FINALIZADA);
    enviar_paquete(socket_kernel_scheduler, &resultado_io);
    liberar_paquete(&resultado_io);
    return;
}
