#include "mmu.h"
#include "cpu.h"

static Segmento *buscar_segmento(uint32_t id) {
    for(uint32_t indice = 0; indice < cpu.n_segmentos; indice++) {
        if (cpu.segmentos[indice].id == id)
            return cpu.segmentos+indice;
    }
    return NULL;
}

typedef struct {
    uint32_t nro_segmento;
    uint32_t desplazamiento;
    Segmento *segmento;
} TraduccionDeDireccion;

static TraduccionDeDireccion
    traducir_direccion(uint32_t dir_logica, uint32_t tamanio)
{
    TraduccionDeDireccion t;
    t.nro_segmento = dir_logica / cpu.segment_max_size;
    t.desplazamiento  = dir_logica % cpu.segment_max_size;

    t.segmento = buscar_segmento(t.nro_segmento);
    if (t.segmento == NULL)
        // SEG_FAULT ??
        return t;

    if (t.desplazamiento+tamanio > t.segmento->limite) {
        log_debug(logger, "SEG_FAULT detectado");
    }

    return t;
}

void mmu_leer_memoria(uint32_t dir_logica, void *lectura, uint32_t tamanio) {
    TraduccionDeDireccion t = traducir_direccion(dir_logica, tamanio);

    log_info(logger,
            "PID: %u - Acción: LEER - Dirección Física: %u:%u - Valor: [WIP]",
            cpu.pid, t.nro_segmento, t.desplazamiento);

    // TODO: Saber a cuáles Memory Stick llamar
}
void mmu_escribir_memoria(uint32_t dir_logica, const void *datos, uint32_t tamanio) {
    TraduccionDeDireccion t = traducir_direccion(dir_logica, tamanio);

    log_info(logger,
            "PID: %u - Acción: ESCRIBIR - Dirección Física: %u:%u - Valor: [WIP]",
            cpu.pid, t.nro_segmento, t.desplazamiento);

    // TODO: Saber a cuáles Memory Stick llamar
}
