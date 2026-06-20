#include "cpu.h"
#include "set_instrucciones.h"
#include "cola_interrupciones.h"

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

    char *ms = config_get_string_value(cpu.config, "MILISEGUNDOS_POR_INSTRUCCION");
    cpu.tiempo_usleep = ms ? strtoul(ms, 0, 10) * 1000u : 1000u*1000u;
}

void crear_conexiones() {
    Paquete handshake = { .operacion = HANDSHAKE_CPU };
    buffer_agregar_uint32(&handshake.payload, cpu.identificador);

    cpu.socket_kernel_scheduler =
        conectar_modulo_con_paquete(&handshake, cpu.config, "KERNEL_SCHEDULER");

    handshake.operacion = HANDSHAKE_CPU_INTERRUPCIONES;
    cpu.socket_interrupciones =
        conectar_modulo_con_paquete(&handshake, cpu.config, "KERNEL_SCHEDULER");

    log_debug(logger, "KS conectado");

    handshake.operacion = HANDSHAKE_CPU;
    cpu.socket_kernel_memory = nueva_conexion(&handshake, cpu.config, "KERNEL_MEMORY");
    liberar_paquete(&handshake);

    Paquete respuesta_km;
    recibir_paquete(cpu.socket_kernel_memory, &respuesta_km);
    if (respuesta_km.operacion != HANDSHAKE_OK) {
        log_error(logger, "El handshake con Kernel Memory falló");
        abort();
    }
    cpu.segment_max_size = buffer_leer_uint32(&respuesta_km.payload);
    liberar_paquete(&respuesta_km);

    log_debug(logger, "KM conectado - segment_max_size = %u", cpu.segment_max_size);


    // KS recibe 2 handshake. El primero siempre es un HANDSHAKE_CPU y el
    // segundo es un HANDSHAKE_CPU_INTERRUPCIONES
    interrupciones_init();
}


void recibir_pid() {
    log_debug(logger, "Pidiéndole el PID a KS");
    Paquete paquete;
    if (!esperar_paquete(&paquete, DEVOLVER_PID, cpu.socket_kernel_scheduler)) {
        log_error(logger, "Conexión con KS cerrada");
        exit(EXIT_FAILURE);
    }
    cpu.pid = buffer_leer_uint32(&paquete.payload);
    liberar_paquete(&paquete);
    log_debug(logger, "PID recibido: %u", cpu.pid);
}

void solicitar_contexto() {
    log_debug(logger, "Solicitando contexto a KM");
    Paquete paquete;

    // Solicitar el contexto asociado al PID...
    crear_paquete(&paquete, SOLICITAR_CONTEXTO);
    buffer_agregar_uint32(&paquete.payload, cpu.pid);
    enviar_paquete(cpu.socket_kernel_memory, &paquete);
    liberar_paquete(&paquete);

    // ...y esperar la respuesta
    if (!esperar_paquete(&paquete, ENVIAR_CONTEXTO, cpu.socket_kernel_memory)) {
        log_error(logger, "Conexión con KM cerrada");
        exit(EXIT_FAILURE);
    }

    // Deserializar el contexto de ejecución:

    // Registros
    buffer_leer_registros(&paquete.payload, &cpu.registros);

    // Tabla de segmentos
    cpu.n_segmentos = buffer_leer_uint32(&paquete.payload);

    // realloc(x, 0) es comportamiento definido por implementación (y en C23
    // directamente es indefinido). En glibc siempre retorna algo que se puede
    // liberar pero en otras librerías estándar o compiladores quizá no es así.
    //
    // En realidad agregué este check porque me saltaba como error en el valgrind
    if (cpu.n_segmentos)
        cpu.segmentos = realloc(cpu.segmentos, sizeof(*cpu.segmentos)*cpu.n_segmentos);
    else {
        free(cpu.segmentos);
        cpu.segmentos = NULL;
    }

    for (uint32_t i = 0; i < cpu.n_segmentos; i++) {
        cpu.segmentos[i].id = buffer_leer_uint32(&paquete.payload);
        cpu.segmentos[i].base = buffer_leer_uint32(&paquete.payload);
        cpu.segmentos[i].limite = buffer_leer_uint32(&paquete.payload);
        log_debug(logger, "segmentos[%u]: id=%u, base=%u, limite=%u", i, cpu.segmentos[i].id, cpu.segmentos[i].base, cpu.segmentos[i].limite);
    }
    liberar_paquete(&paquete);

    char *str_registros = registros_a_string(&cpu.registros);
    log_debug(logger, "Contexto recibido: %s; %u segmento(s)", str_registros, cpu.n_segmentos);
    free(str_registros);
}

char *cpu_fetch() {
    log_info(logger, "## PID: %u - FETCH - Program Counter: %u", cpu.pid, cpu.registros.pc);

    Paquete paquete;

    crear_paquete(&paquete, SOLICITAR_INSTRUCCION);
    buffer_agregar_uint32(&paquete.payload, cpu.pid);
    buffer_agregar_uint32(&paquete.payload, cpu.registros.pc);
    enviar_paquete(cpu.socket_kernel_memory, &paquete);
    liberar_paquete(&paquete);

    esperar_paquete(&paquete, ENVIAR_INSTRUCCION, cpu.socket_kernel_memory);
    char *instruccion = buffer_leer_string(&paquete.payload);
    liberar_paquete(&paquete);

    return instruccion;
}

// Genera un string para loggear la instrucción que se va a ejecutar, y la loggea
static void log_instruccion(char *const *tokens) {
    char mensaje_log[512];
    // Inicializar string con el PID y la instrucción
    snprintf(mensaje_log, sizeof(mensaje_log),
            "## PID: %u - Ejecutando: %s", cpu.pid, tokens[0]
            );

    // Concatenar parámetros (operandos, la cantidad que haya, no verifico validez)
    for (tokens++; *tokens != NULL; tokens++) {
        strncat(mensaje_log, " - ", sizeof(mensaje_log)-1); // separados con '-'
        strncat(mensaje_log, *tokens, sizeof(mensaje_log)-1);
    }
    log_info(logger, "%s", mensaje_log);
}

// Decode: buscar una instrucción dentro del set que coincida
static FuncionInstruccion buscar_instruccion(const char *mnemonico) {

    // Búsqueda secuencial
    for(unsigned i = 0; i < cantidad_instrucciones; i++)
        if (!strcmp(mnemonico, tabla_instrucciones[i].mnemonico))
            return tabla_instrucciones[i].funcion;

    return NULL;
}

void cpu_decode_execute(char *instruccion_completa) {
    // Separo el string en tokens
    char **tokens = string_split(instruccion_completa, " ");
    // tokens[0]:             opcode
    // tokens[1 en adelante]: operandos

    // Decode
    FuncionInstruccion funcion = buscar_instruccion(tokens[0]);
    if (funcion) {
        // Execute
        log_instruccion(tokens);
        funcion(tokens+1);
    } else
        log_warning(logger, "Instruccion no reconocida: %s", tokens[0]);

    string_array_destroy(tokens);
    cpu.registros.pc++;
}

void cpu_check_interrupt() {

    // ~~~~~~~~~~ WIP ~~~~~~~~~~ //

    Interrupcion *i = buscar_interrupcion(cpu.pid);
    if (i == NULL) {
        log_debug(logger, "No hay interrupciones para pid=%u", cpu.pid);
        return;
    }

    log_info(logger, "## Interrupción recibida");
    log_debug(logger, "Info interrupción: pid=%u, tipo=%i", i->pid, i->tipo);

    enviar_contexto();

    // El proceso debe bloquearse...
    Paquete paq = { PEDIDO_DESALOJO_INTERRUPCION };
    buffer_agregar_uint32(&paq.payload, cpu.pid);
    buffer_agregar_uint32(&paq.payload, i->tipo);
    enviar_paquete(cpu.socket_interrupciones, &paq);
    liberar_paquete(&paq);

    // ...por eso ahora hay que pedirle a KS un proceso de la cola READY
    recibir_pid();
    solicitar_contexto();
}

void enviar_contexto() {
    log_debug(logger, "Enviando contexto a KM");
    Paquete paquete = { .operacion = ENVIAR_CONTEXTO };

    buffer_agregar_uint32(&paquete.payload, cpu.pid);
    buffer_agregar_registros(&paquete.payload, &cpu.registros);
    // Agregar tabla de segmentos (TODO: ¿¿hace falta??)
    buffer_agregar_uint32(&paquete.payload, cpu.n_segmentos);
    for (uint32_t i = 0; i < cpu.n_segmentos; i++) {
        buffer_agregar_uint32(&paquete.payload, cpu.segmentos[i].id);
        buffer_agregar_uint32(&paquete.payload, cpu.segmentos[i].base);
        buffer_agregar_uint32(&paquete.payload, cpu.segmentos[i].limite);
    }

    enviar_paquete(cpu.socket_kernel_memory, &paquete);
    liberar_paquete(&paquete);
    log_debug(logger, "Contexto enviado");
}
