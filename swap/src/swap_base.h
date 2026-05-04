#ifndef SWAP_BASE_H
#define SWAP_BASE_H
#include <utils/conexion.h>
#include <pthread.h>
#include <utils/base.h>

//Variables globales
extern uint32_t tamanio_total;
extern uint32_t tamanio_bloque;

//Dada la info, escribe en un bloque completo del archivo
void escribir_bloque(FILE* archivo, uint32_t bloque, void* info); 

//lee un bloque del archivo y lo guarda en Infoleida
void leer_bloque(FILE* archivo, uint32_t bloque, void* InfoLeida);


#endif /* SWAP_BASE_H */