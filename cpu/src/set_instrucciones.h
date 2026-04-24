#pragma once
#include "cpu.h"

typedef struct {
    const char *mnemonico;
    void (*funcion)(char **);
} Instruccion;

extern const Instruccion set_instrucciones[];
extern const unsigned cantidad_instrucciones;
