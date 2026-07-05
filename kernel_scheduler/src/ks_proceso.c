#include "ks_proceso.h"
#include "ks_colas.h"
#include "ks_conexiones.h"

t_proceso *crear_proceso(uint32_t pid, uint32_t prioridad) {
    t_proceso *nuevo = malloc(sizeof(t_proceso)); //Lucas: le digo que reserve memoria en el heap la cantidad que calculo
    if (nuevo == NULL) {
        log_error(logger, "ERROR: malloc fallO al intentar crear_proceso");
        return NULL;
    }
    nuevo->pid = pid;
    nuevo->prioridad = prioridad;
    nuevo->estado = ESTADO_NEW; //por defecto
    nuevo->quantum_restante = 0;
    nuevo->momento_suspension = 0;
    nuevo->path_instrucciones = NULL;
    nuevo->id_cpu_origen = -1;
    sem_init(&nuevo->sem_en_blocked, 0, 0); //inicializar en 0 (bloqueante)
    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pid);
    return nuevo;
}

void destruir_proceso(t_proceso *proceso) { //Lucas: para mejor claridad nomas
    //if (proceso == NULL) return;
    sem_destroy(&proceso->sem_en_blocked); //libero el semaforo del proceso
    free(proceso->path_instrucciones);
    free(proceso);
}

char *estado_a_string(estado_proceso estado) { //para los logs
    switch(estado) {
        case ESTADO_NEW: return "NEW";
        case ESTADO_READY: return "READY";
        case ESTADO_EXEC: return "EXEC";
        case ESTADO_BLOCKED: return "BLOCKED";
        case ESTADO_EXIT: return "EXIT";
        case ESTADO_SUSP_READY: return "SUSP. READY"; //lo dejo mejor como el TP
        case ESTADO_SUSP_BLOCKED: return "SUSP. BLOCKED";
        default: return "DESCONOCIDO";
    }
}

static void solicitar_creacion_proceso_a_memoria(uint32_t pid, const char *path) {
    Paquete paquete_crear;
    crear_paquete(&paquete_crear, CREAR_PROCESO);
    buffer_agregar_uint32(&paquete_crear.payload, pid);
    buffer_agregar_string(&paquete_crear.payload, path);
    // Marcos: enviar_a_kernel_memory(&paquete_crear); (???) //Lucas: bro, te haces al capo, y sos terrible capo, te quiero amigo 
    enviar_a_kernel_memory(&paquete_crear);
    liberar_paquete(&paquete_crear);
}

//Lucas: basicamente el tp exige que el KS arranque con un proceso inicial (PID0) que es el padre de todos los procesos del sistema
void cargar_proceso_inicial(const char *path_archivo_instrucciones){
    
    if (path_archivo_instrucciones == NULL){
        log_error(logger, "No se especifico el path del proceso inicial (argv[2])"); //Lucas:por si alguien hace por error cargar_proceso_inicial(NULL) xd
        exit(EXIT_FAILURE);
    }

    t_proceso *proceso_inicial = crear_proceso(0, 0); //Lucas: PID = 0   , prioridad = 0 (que es la maxima en el tp)
    proceso_inicial->path_instrucciones = strdup(path_archivo_instrucciones);
    agregar_a_new(proceso_inicial);

    solicitar_creacion_proceso_a_memoria(0, path_archivo_instrucciones); //Lucas: le avisamos a KM que cree el proce ahi tambien, KM tiene que cargar las instruciones en memoria para la CPU pueda pedirlas
}
