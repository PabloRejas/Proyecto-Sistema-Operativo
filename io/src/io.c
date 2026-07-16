#include "io.h"

static void contestar_finalizacion_io(uint32_t pid) {
    Paquete resultado_io;
    crear_paquete(&resultado_io, IO_FINALIZADA);
    buffer_agregar_uint32(&resultado_io.payload, pid);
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
    log_info(logger, "## PID: %d - Inicio de IO", pid);

    //Loggear solicitud de input
    log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cantidad);

    //Leer input del usuario
    char *input = malloc(cantidad + 1);
    if (fgets(input, cantidad + 1, stdin) == NULL) {
        log_error(logger, "error fgets() ¿EOF leído?");
        input[0] = '\0'; // cadena vacía
    }
    else {
        // Quitar el '\n' del final
        char *puntero_newline = strchr(input, '\n');
        if (puntero_newline) {
            *puntero_newline = '\0';
        } else {
            // Marcos(16/7): Ignorar los caracteres que sobraron para que los próximos fgets() no los lean.
            // Si el input no contiene un '\n', es porque la cadena no entraba => sobraron caracteres
            int c;
            do
                c = fgetc(stdin);
            while ( c != '\n' && c != EOF );
        }
    }

    //validaciones del input
    //
    // Marcos(16/7): dejo el código que estaba antes, pero creo que esto era
    // para borrar el '\n' de la cadena, cosa que resolví de otra forma más
    // arriba
    /*
    size_t len = strlen(input);
    if (len > 0 && input[len - 1] == '\n') {
        input[cantidad - 1] = '\0';
        len = strlen(input);
    }
    //*/
    size_t len = strlen(input);
    // Llenar con ceros el espacio libre
    //
    // Marcos(16/7): quité el if (len < cantidad), no hacía falta ya que memset
    //               acepta un tamaño 0 sin problemas
    memset(input + len, '\0', cantidad - len);

    log_debug(logger, "Entrada procesada: %s", input);

    //loggear fin de IO
    log_info(logger, "## PID: %d - Fin de IO", pid);

    //Enviar respuesta al KS con IO_FINALIZADA, incluyendo el input del usuario

    // Marcos(15/7) "pasamanos" para que KS recuerde dónde guardar los datos
    uint32_t direccion = buffer_leer_uint32(&paquete->payload);

    Paquete resultado_io;
    crear_paquete(&resultado_io, IO_STDIN_FINALIZADA);
    buffer_agregar_uint32(&resultado_io.payload, pid);
    buffer_agregar_uint32(&resultado_io.payload, direccion);
    buffer_agregar_uint32(&resultado_io.payload, cantidad);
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
    log_info(logger, "## PID: %d - Inicio de IO", pid);

    // Loggear contenido a imprimir
    log_info(logger, "## PID: %d - Contenido a imprimir: %s", pid, cadena);

    // Imprimir cadena por pantalla
    printf("%s\n", cadena);

    // Loggear fin de IO
    log_info(logger, "## PID: %d - Fin de IO", pid);

    // Enviar respuesta al KS con IO_FINALIZADA
    contestar_finalizacion_io(pid);

    free(cadena);
    return;
}
void io_sleep(Paquete *paquete){
    //Leer PID del buffer
    uint32_t pid = buffer_leer_uint32(&paquete->payload);

    //Leer tiempo del buffer
    uint32_t tiempo = buffer_leer_uint32(&paquete->payload);

    // Loggear inicio de IO
    log_info(logger, "## PID: %d - Inicio de IO", pid);

    //Loggear inicio
    log_info(logger, "## PID: %d - Haciendo sleep por %d milisegundos.", pid, tiempo);

    //Ejecutar usleep (Se multiplica por 1000 para convertir a milisegundos)
    usleep(tiempo * 1000);

    //Loggear fin
    log_info(logger, "## PID: %d - Fin de IO", pid);

    //Enviar respuesta al KS con IO_FINALIZADA
    contestar_finalizacion_io(pid);

    return;
}
