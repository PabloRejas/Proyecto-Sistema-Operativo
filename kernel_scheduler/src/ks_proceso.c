#include "ks_proceso.h"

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
    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pid);
    return nuevo;
}

void destruir_proceso(t_proceso *proceso) { //Lucas: para mejor claridad nomas
    free(proceso);
}

char *estado_a_string(estado_proceso estado) { //para los logs
    switch(estado) {
        case ESTADO_NEW: return "NEW";
        case ESTADO_READY: return "READY";
        case ESTADO_EXEC: return "EXEC";
        case ESTADO_BLOCKED: return "BLOCKED";
        case ESTADO_EXIT: return "EXIT";
        case ESTADO_SUSP_READY: return "SUSP_READY";
        case ESTADO_SUSP_BLOCKED: return "SUSP_BLOCKED";
        default: return "DESCONOCIDO";
    }
}



