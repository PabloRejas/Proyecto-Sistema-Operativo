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

typedef struct {
    uint32_t offset;
    uint32_t tamanio;
    uint32_t ip;
    char *puerto;
} MemoryStick;

static uint32_t nro_memory_sticks;
static MemoryStick *memory_sticks = NULL;

void mmu_sincronizar_memory_sticks() {
    Paquete paq = { LISTAR_MEMORY_STICKS };
    enviar_paquete(cpu.socket_kernel_memory, &paq);

    recibir_paquete(cpu.socket_kernel_memory, &paq);
    nro_memory_sticks = buffer_leer_uint32(&paq.payload);

    liberar_mmu();
    memory_sticks = malloc(sizeof(*memory_sticks)*nro_memory_sticks);

    for (uint32_t stick = 0; stick < nro_memory_sticks; stick++) {
        memory_sticks[stick].offset  = buffer_leer_uint32(&paq.payload);
        memory_sticks[stick].tamanio = buffer_leer_uint32(&paq.payload);
        memory_sticks[stick].ip      = buffer_leer_uint32(&paq.payload);
        memory_sticks[stick].puerto  = buffer_leer_string(&paq.payload);
    }
}

void liberar_mmu() {
    if (memory_sticks == NULL)
        return;
    for (uint32_t i = 0; i < nro_memory_sticks; i++)
        free(memory_sticks[i].puerto);
    free(memory_sticks);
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
