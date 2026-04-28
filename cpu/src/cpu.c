#include "cpu.h"
#include "set_instrucciones.h"

CPU cpu = {};

void inicializar_cpu(int argc, char **argv) {

    // Leer argumentos de consola
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Identificador]\n", *argv);
        exit(EXIT_FAILURE);
    }
    cpu.config = iniciar_config(argv[1]);
    cpu.identificador = strtoul(argv[2], NULL, 10);

    // Definir los nombres de los archivos de logs
    const char *log_dir = "logs";
    char log_file[128], log_name[128];
    snprintf(log_file, sizeof(log_file), "%s/cpu%u.log", log_dir, cpu.identificador);
    snprintf(log_name, sizeof(log_name), "cpu%u", cpu.identificador);

    // Para organizar los múltiples archivos log de CPU en un único directorio
    crear_directorio(log_dir);

    iniciar_logger(log_file, log_name, cpu.config);
}

void enviar_id_cpu(int socket) {
    enviar_bytes(socket, &cpu.identificador, sizeof(cpu.identificador));
}

uint32_t recibir_pid() {
    Paquete paquete;
    esperar_paquete(&paquete, ENVIAR_PID, cpu.socket_kernel_scheduler);
    uint32_t pid = buffer_leer_uint32(&paquete.payload);
    liberar_paquete(&paquete);
    return pid;
}

void solicitar_contexto(uint32_t pid) {
    Paquete paquete;

    // Solicitar el contexto asociado al PID...
    crear_paquete(&paquete, SOLICITAR_CONTEXTO);
    buffer_agregar_uint32(&paquete.payload, pid);
    enviar_paquete(cpu.socket_kernel_memory, &paquete);
    liberar_paquete(&paquete);

    // ...y esperar la respuesta
    esperar_paquete(&paquete, ENVIAR_CONTEXTO, cpu.socket_kernel_scheduler);

    // TODO: deserializar el contexto de ejecución
    liberar_paquete(&paquete);
}

char *cpu_fetch(uint32_t pid) {
    Paquete paquete;

    crear_paquete(&paquete, SOLICITAR_INSTRUCCION);
    buffer_agregar_uint32(&paquete.payload, pid);
    buffer_agregar_uint32(&paquete.payload, cpu.registros.pc);
    enviar_paquete(cpu.socket_kernel_memory, &paquete);
    liberar_paquete(&paquete);

    esperar_paquete(&paquete, ENVIAR_INSTRUCCION, cpu.socket_kernel_scheduler);
    char *instruccion = buffer_leer_string(&paquete.payload);
    liberar_paquete(&paquete);

    return instruccion;
}

// WIP
void cpu_decode_execute(char *instruccion_completa) {
    // Separo el string en tokens
    char **tokens = string_split(instruccion_completa, " ");

    const char *mnemonico = tokens[0];

    // Decode (buscar una instrucción dentro del set que coincida)
    // Una búsqueda secuencial de toda la vida xD
    for(unsigned i = 0; i < cantidad_instrucciones; i++) {
        if (!strcmp(mnemonico, set_instrucciones[i].mnemonico)) {
            char **argumentos = tokens+1;

            // Execute

            // TODO: hacerlo bien xD
            log_info(logger, "## PID: <PID> - Ejecutando: %s - %s %s",
                    mnemonico,
                    argumentos[0],
                    argumentos[1]
                    );

            // set_instrucciones es una tabla que asocia el string de la
            // instrucción con una función para ejecutarla.
            (set_instrucciones[i].funcion)(argumentos);
            break;
        }

    }
    string_array_destroy(tokens);

    cpu.registros.pc++;
}
