#ifndef __KS_PROCESO_H__
#define __KS_PROCESO_H__

#include "ks_base.h"
#include <commons/collections/list.h>
#include <time.h>
#include <semaphore.h>

typedef enum {
    ESTADO_NEW,
    ESTADO_READY,
    ESTADO_EXEC,
    ESTADO_BLOCKED,
    ESTADO_EXIT,
    ESTADO_SUSP_READY,
    ESTADO_SUSP_BLOCKED
} estado_proceso;

typedef struct {
    uint32_t pid;
    uint32_t prioridad;
    estado_proceso estado;
    uint32_t quantum_restante;
    char *path_instrucciones;
    time_t momento_suspension;
    int32_t id_cpu_origen; //lucas(15/6): cuando el proceso se bloq por MEM_ALLOC/FREE necesito recordar q CPU lo pidio, asi cuando KM me responde puedo reenviarlo a la MISMA CPU (no a cualquiera)
    sem_t sem_en_blocked; //  señaliza cuando el proceso llegó a BLOCKED
    sem_t sem_creado_en_km; // señaliza cuando KM confirma PROCESO_CREADO_OK (evita mandarlo a READY/EXEC antes de tiempo)
    bool creado_en_km_ok; // resultado de esa confirmación (false = KM no pudo crearlo, ej. no encontró el archivo)
} t_proceso;

t_proceso *crear_proceso(uint32_t pid, uint32_t prioridad); //lucas: puntero para que sobreviva en el heap
void destruir_proceso(t_proceso *proceso);
char *estado_a_string(estado_proceso estado);

void cargar_proceso_inicial(const char *path_archivo_instrucciones);

bool solicitar_creacion_proceso_a_memoria(t_proceso *proceso, const char *path);

#endif
