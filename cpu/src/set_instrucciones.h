#pragma once
#include "cpu.h"

typedef void (*FuncionInstruccion)(char**);

typedef struct {
    const char *mnemonico;
    FuncionInstruccion funcion;
} EntradaTablaInstrucciones;

extern const EntradaTablaInstrucciones tabla_instrucciones[];
extern const unsigned cantidad_instrucciones;
