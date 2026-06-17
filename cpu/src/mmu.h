#pragma once
#include <utils/base.h>

void mmu_leer_memoria(uint32_t direccion_logica, void *datos, uint32_t tamanio_datos);
void mmu_escribir_memoria(uint32_t direccion_logica, const void *datos, uint32_t tamanio_datos);
