#ifndef __KS_PROCESO_H__
#define __KS_PROCESO_H__

#include "ks_base.h"
#include <commons/collections/list.h>

typedef enum {
    ESTADO_NEW,
    ESTADO_READY,
    ESTADO_EXEC,
    ESTADO_BLOCKED,
    ESTADO_EXIT,
    ESTADO_SUSP_READY, //Lucas: los SUSP corresponden al Checkpoint 3, asi que faltara de implementar mas adelante...
    ESTADO_SUSP_BLOCKED
} estado_proceso;

typedef struct {
    uint32_t pid;
    uint32_t prioridad;
    estado_proceso estado;
    uint32_t quantum_restante;
    char *path_instrucciones;
} t_proceso;

t_proceso *crear_proceso(uint32_t pid, uint32_t prioridad); //lucas: puntero para que sobreviva en el heap
void destruir_proceso(t_proceso *proceso);
char *estado_a_string(estado_proceso estado);

void cargar_proceso_inicial(const char *path_archivo_instrucciones);

#endif


