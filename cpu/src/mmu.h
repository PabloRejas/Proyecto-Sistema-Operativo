#pragma once
#include <utils/base.h>

// Debe llamarse al menos una vez antes de leer y/o escribir.
//
// Le pide a KM un listado de todos los memory sticks que están conectados en
// ese momento determinado.
void mmu_sincronizar_memory_sticks();

// Libera la memoria que se malloc()eó (? en mmu_sincronizar_memory_sticks()
void liberar_mmu();

void mmu_leer_memoria(uint32_t direccion_logica, void *datos, uint32_t tamanio_datos);
void mmu_escribir_memoria(uint32_t direccion_logica, void *datos, uint32_t tamanio_datos);

void mmu_manejar_segfault();
