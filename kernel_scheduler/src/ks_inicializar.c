#include "ks_base.h"
#include "ks_colas.h"

t_config *config;
int socket_servidor;
int socket_kernel_memory;

char *planificador_algoritmo = NULL;
uint32_t quantum_rr = 0;
t_dictionary *lista_mutexes = NULL;
bool desalojo_entre_colas = false;

uint32_t suspension_timeout = 0;

void inicializar_kernel_scheduler(int argc, char **argv) {
    if (argc != 3){
        fprintf(stderr, "Uso: %s [Archivo Config] [Path al Proceso Inicial]\n", *argv);
        exit(EXIT_FAILURE);
    }

    config = iniciar_config(argv[1]);
    iniciar_logger("kernel_scheduler.log", "KSched", config);

    planificador_algoritmo = strdup(config_get_string_value(config, "PLANIFICATION_ALGORITHM")); //strdup hace una copia propia,asi si despues destruimos el config, nuestro string sigue vivo xd
    quantum_rr = config_get_int_value(config, "RR_QUANTUM");

    inicializar_colas();
    lista_mutexes = dictionary_create();

    //lucas: para el debugging xd
    log_debug(logger, "Algoritmo: %s | quantum: %u", planificador_algoritmo, quantum_rr);

    suspension_timeout = config_get_int_value(config, "SUSPENSION_TIMEOUT");
    log_debug(logger, "SUSPENSION_TIMEOUT cargado: %u ms", suspension_timeout);

    char *valor = config_get_string_value(config, "QUEUE_PREEMPTION");
    desalojo_entre_colas = (valor != NULL && strcmp(valor, "TRUE") == 0);
}
