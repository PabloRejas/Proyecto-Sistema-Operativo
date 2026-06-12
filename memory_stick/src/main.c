#include <utils/conexion.h>
#include <signal.h>
#include <errno.h>
#include "ms_base.h"
#include "ms_inicializar.h"

static volatile sig_atomic_t ms_ejecutando = 1;

static void manejador_sigint(int sig) {
    ms_ejecutando = 0;
    // Cierra el socket servidor para desbloquear el accept()
    if (ms_config != NULL && ms_config->socket_servidor != -1)
        close(ms_config->socket_servidor);
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Tamaño]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    signal(SIGINT, manejador_sigint);

    t_memory_stick_config* memory_stick = inicializar_memory_stick(argv[1], argv[2]);

    ms_iniciar_servidor(memory_stick);

    // Conectar al Kernel Memory enviando el tamaño del stick
    Paquete paquete;
    crear_paquete(&paquete, HANDSHAKE_MS);
    buffer_agregar_uint32(&paquete.payload, memory_stick->tamanio_stick);
    
    memory_stick->socket_cliente = conectar_modulo_con_paquete(&paquete, config, "KERNEL_MEMORY");

    log_info(logger, "## Conectado a Kernel Memory"); // log obligatorio

    // Loop principal: atender CPUs (y KM si se conecta directamente)
    while (ms_ejecutando) {
        int socket_cliente = esperar_cliente(memory_stick->socket_servidor);

        if (socket_cliente == -1) {
            if (!ms_ejecutando) break;
            continue;
        }

        int* copia = malloc(sizeof(int));
        *copia = socket_cliente;

        pthread_t thread;
        if (pthread_create(&thread, NULL, thread_atender_cliente_ms, copia) != 0) {
            log_error(logger, "Error al crear thread para cliente");
            close(socket_cliente);
            free(copia);
            continue;
        }
        pthread_detach(thread);
    }

    // Limpieza
    log_info(logger, "Cerrando Memory Stick...");
    free(memory_stick->memoria);
    free(memory_stick->puerto_escucha);
    free(memory_stick);
    log_destroy(logger);
    config_destroy(config);

    return 0;
}