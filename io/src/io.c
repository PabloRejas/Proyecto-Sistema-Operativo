#include "io.h"

static void contestar_finalizacion_io(void) {
    Paquete resultado_io;
    crear_paquete(&resultado_io, IO_FINALIZADA);
    enviar_paquete(socket_kernel_scheduler, &resultado_io);
    liberar_paquete(&resultado_io);
    return;
}

void io_stdin(Paquete *paquete){
    //Leer PID del buffer
    uint32_t pid = buffer_leer_uint32(&paquete->payload);

    //Leer cantidad a leer del buffer
    uint32_t cantidad = buffer_leer_uint32(&paquete->payload);

    // Loggear inicio de IO
    log_trace(logger, "## PID: %d - Inicio de IO", pid);

    //Loggear solicitud de input
    log_trace(logger, "## PID: %d - Ingrese %d caracteres:", pid, cantidad);

    //Leer input del usuario
    char *input = malloc(cantidad + 1);
    fgets(input, cantidad + 1, stdin);

    //validaciones del input
    if (input[strlen(input) - 1] == '\n') {
        input[strlen(input) - 1] = '\0';
    }
    if (strlen(input) > cantidad) {
        input[cantidad] = '\0';
    }
    if (strlen(input) < cantidad) {
        memset(input + strlen(input), '\0', cantidad - strlen(input));
    }

    //loggear fin de IO
    log_trace(logger, "## PID: %d - Fin de IO", pid);

    //Enviar respuesta al KS con IO_FINALIZADA, incluyendo el input del usuario
    Paquete resultado_io;
    crear_paquete(&resultado_io, IO_FINALIZADA);
    buffer_agregar(&resultado_io.payload, &pid, sizeof(uint32_t));
    buffer_agregar(&resultado_io.payload, input, cantidad);
    enviar_paquete(socket_kernel_scheduler, &resultado_io);
    liberar_paquete(&resultado_io);
    free(input);

    return;
}
void io_stdout(Paquete *paquete){
    // Leer PID del buffer
    uint32_t pid = buffer_leer_uint32(&paquete->payload);

    // Leer cadena a imprimir del buffer
    char *cadena = buffer_leer_string(&paquete->payload);

    // Loggear inicio de IO
    log_trace(logger, "## PID: %d - Inicio de IO", pid);

    // Imprimir cadena por pantalla
    printf("%s", cadena);

    // Loggear contenido a imprimir
    log_trace(logger, "## PID: %d - Contenido a imprimir: %s", pid, cadena);

    // Loggear fin de IO
    log_trace(logger, "## PID: %d - Fin de IO", pid);

    // Enviar respuesta al KS con IO_FINALIZADA
    contestar_finalizacion_io();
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
