#include <utils/hello.h>

#include "cpu.h"

int main(int argc, char* argv[]) {

    inicializar_cpu(argc, argv);

    cpu.socket_kernel_scheduler =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_SCHEDULER");
    
    enviar_id_cpu(cpu.socket_kernel_scheduler);

    cpu.socket_kernel_memory =
        conectar_modulo(HANDSHAKE_CPU, cpu.config, "KERNEL_MEMORY");
        
    enviar_id_cpu(cpu.socket_kernel_memory);

    //*
    // PROOF OF CONCEPT ciclo de la CPU

    Paquete paquete;

    // Recibir el PID
    recibir_paquete(cpu.socket_kernel_scheduler, &paquete);
    if (paquete.opcode != ENVIAR_PID) {
        log_error(logger, "re cualquiera el opcode");
        exit(EXIT_FAILURE);
    }
    uint32_t pid = buffer_leer_uint32(&paquete.payload);
    destruir_buffer(&paquete.payload);

    // Solicitar el contexto asociado al PID...
    paquete.opcode = SOLICITAR_CONTEXTO;
    crear_buffer(&paquete.payload);
    buffer_agregar_uint32(&paquete.payload, pid);
    enviar_paquete(cpu.socket_kernel_memory, &paquete);
    destruir_buffer(&paquete.payload);

    // ...y esperar la respuesta
    recibir_paquete(cpu.socket_kernel_memory, &paquete);
    if (paquete.opcode != ENVIAR_CONTEXTO) {
        log_error(logger, "re cualquiera el opcode");
        exit(EXIT_FAILURE);
    }
    // TODO: deserializar el contexto de ejecución
    destruir_buffer(&paquete.payload);


    // fetch
    paquete.opcode = SOLICITAR_INSTRUCCION;
    crear_buffer(&paquete.payload);
    buffer_agregar_uint32(&paquete.payload, pid);
    buffer_agregar_uint32(&paquete.payload, cpu.registros.pc);
    enviar_paquete(cpu.socket_kernel_memory, &paquete);
    destruir_buffer(&paquete.payload);

    recibir_paquete(cpu.socket_kernel_memory, &paquete);
    if (paquete.opcode != ENVIAR_INSTRUCCION) {
        log_error(logger, "re cualquiera el opcode");
        exit(EXIT_FAILURE);
    }
    char *instruccion = buffer_leer_string(&paquete.payload);
    destruir_buffer(&paquete.payload);
    cpu_decode_execute(instruccion);
    free(instruccion);
    // TODO: Esto de destruir_buffer todo el tiempo quizás se puede evitar 🤔


    log_destroy(logger);
    config_destroy(cpu.config);
    return 0;
}
