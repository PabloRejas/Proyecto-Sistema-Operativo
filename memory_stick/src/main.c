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
    signal(SIGPIPE, SIG_IGN);

    t_memory_stick_config* memory_stick = inicializar_memory_stick(argv[1], argv[2]);

    // Conectar al Kernel Memory enviando el tamaño del stick y el puerto de escucha
    Paquete paquete;
    crear_paquete(&paquete, HANDSHAKE_MS);
    buffer_agregar_uint32(&paquete.payload, memory_stick->tamanio_stick);
    memory_stick->socket_cliente = nueva_conexion(&paquete, config, "KERNEL_MEMORY");

    // marcos(18/6): Se recibirá de KM un puerto con el que se intentará crear
    // un server para los CPUs. Si no se puede crear, se le pedirá otro puerto a
    // KM hasta que funcione.
    while(1) {
        Paquete respuesta_km;
        recibir_paquete(memory_stick->socket_cliente, &respuesta_km);
        if (respuesta_km.operacion != HANDSHAKE_OK) {
            log_error(logger, "Error en el handshake con KM");
            liberar_paquete(&respuesta_km);
            exit(EXIT_FAILURE);
        }
        uint32_t puerto_escucha = buffer_leer_uint32(&respuesta_km.payload);
        liberar_paquete(&respuesta_km);

        char *puerto_escucha_str = string_from_format("%u", puerto_escucha);
        memory_stick->socket_servidor = intentar_iniciar_servidor(puerto_escucha_str);
        free(puerto_escucha_str);

        if (memory_stick->socket_servidor != -1) {
            Paquete paq_ok = { HANDSHAKE_MS_PUERTO_OK };
            enviar_paquete(memory_stick->socket_cliente, &paq_ok);
            log_debug(logger, "Escuchando en puerto %u...", puerto_escucha);
            break;
        }
        Paquete paq_error = { HANDSHAKE_MS_PUERTO_ERROR };
        enviar_paquete(memory_stick->socket_cliente, &paq_error);
    }
    log_info(logger, "## Conectado a Kernel Memory"); // log obligatorio

        // Hilo dedicado para escuchar mensajes del KM (BSOD, etc)
    int* socket_km = malloc(sizeof(int));
    *socket_km = memory_stick->socket_cliente;
    pthread_t hilo_km;
    if (pthread_create(&hilo_km, NULL, thread_atender_km, socket_km) != 0) {
        log_error(logger, "Error al crear hilo para Kernel Memory");
        free(socket_km);
        exit(EXIT_FAILURE);
    }
pthread_detach(hilo_km);
    // Loop principal: aceptar CPUs
    while (ms_ejecutando) {
        int socket_cpu = esperar_cliente(memory_stick->socket_servidor);

        if (socket_cpu == -1) {
            if (!ms_ejecutando) break;
            continue;
        }

        int* copia = malloc(sizeof(int));
        *copia = socket_cpu;

        pthread_t hilo_cpu;
        if (pthread_create(&hilo_cpu, NULL, thread_atender_cpu, copia) != 0) {
            log_error(logger, "Error al crear thread para cliente");
            close(socket_cpu);
            free(copia);
            continue;
        }
        pthread_detach(hilo_cpu);
    }
        
    //limpieza y cierre
    log_info(logger, "Cerrando Memory Stick...");
    free(memory_stick->memoria);
    free(memory_stick);
    log_destroy(logger);
    config_destroy(config);

    return 0;
}
