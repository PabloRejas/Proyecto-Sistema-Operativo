#ifndef CPU_LOG_H_
#define CPU_LOG_H_

#include <utils/base.h>
#include <utils/compartidos/registros.h>
#include <utils/conexion.h>
#include <pthread.h>

typedef struct {
    uint32_t id;
    uint32_t base;
    uint32_t limite;
} Segmento;

typedef struct {
    t_config *config;
    uint32_t pid;
    uint32_t identificador;

    // ~~~~~~~~~~ Contexto de ejecución ~~~~~~~~~~
    Registros registros;
    // Los segmentos están como array porque mantienen su tamaño hasta que se
    // descartan por completo en un desalojo
    uint32_t n_segmentos;
    Segmento *segmentos;

    uint32_t segment_max_size;

    // ~~~~~~~~~~ Sockets ~~~~~~~~~~
    int socket_kernel_scheduler,
        // Un hilo hace recv() y el otro hace send(). CREO que no necesita mutex
        socket_interrupciones,
        socket_kernel_memory;

    uint32_t tiempo_usleep;

    enum {
        CPU_ESTADO_NORMAL,
        CPU_SYSCALL_EJECUTADA,
        CPU_SEG_FAULT_DETECTADO,
    } estado;
} CPU;

extern CPU cpu;
void inicializar_cpu(int argc, char **argv);
// no darle bola al signal_number :P
void destruir_cpu(int signal_number);
// Para atender un CTRL+C
void inicializar_signals_cpu();

void crear_conexiones();

void recibir_pid();
void solicitar_contexto();
char *cpu_fetch();

// testeando :(
void cpu_decode_execute(char *instruccion_completa);

void cpu_check_interrupt();

void enviar_contexto();

#endif
