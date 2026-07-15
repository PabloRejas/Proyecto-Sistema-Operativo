#pragma once
#include <utils/base.h>
#include "cpu.h"

// Debe llamarse al menos una vez antes de leer y/o escribir.
//
// Le pide a KM un listado de todos los memory sticks que están conectados en
// ese momento determinado.
void mmu_sincronizar_memory_sticks();

// Libera la memoria que se malloc()eó (? en mmu_sincronizar_memory_sticks()
void liberar_mmu();


typedef struct {
    uint32_t nro_segmento;
    uint32_t desplazamiento;
    uint32_t dir_fisica; // = segmento->base + desplazamiento
    Segmento *segmento;
} TraduccionDeDireccion;

TraduccionDeDireccion traducir_direccion(uint32_t dir_logica, uint32_t tamanio_total);


void mmu_leer_memoria(uint32_t direccion_logica, void *datos, uint32_t tamanio_datos);
void mmu_escribir_memoria(uint32_t direccion_logica, void *datos, uint32_t tamanio_datos);

void mmu_manejar_segfault();
