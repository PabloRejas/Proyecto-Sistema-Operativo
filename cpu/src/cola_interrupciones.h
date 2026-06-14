#pragma once
#include <commons/collections/queue.h>
#include <utils/conexion.h>

typedef struct {
    uint32_t pid;
    op_code tipo;
} Interrupcion;

extern t_queue *interrupciones_pendientes; // Interrupcion

void interrupciones_init();
void interrupciones_destroy();

// Retorna NULL si no se recibió ninguna interrupción para el pid determinado.
// Descarta las interrupciones que no coinciden con el pid.
Interrupcion *buscar_interrupcion(uint32_t pid);
