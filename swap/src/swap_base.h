#ifndef SWAP_BASE_H
#define SWAP_BASE_H
#include <utils/conexion.h>
#include <pthread.h>
#include <utils/base.h>

//Variables globales
extern uint32_t tamanio_total;
extern uint32_t tamanio_bloque;
extern t_config *config;
extern FILE* archivo_swap;
extern pthread_mutex_t mutex_archivo_swap;

//Dada la info, escribe en un bloque completo del archivo
void escribir_bloque(FILE* archivo, uint32_t bloque, void* info); 

//lee un bloque del archivo y lo guarda en Infoleida
void leer_bloque(FILE* archivo, uint32_t bloque, void* InfoLeida);

void atender_kernel_memory(int socket_kernel_memory);

#endif /* SWAP_BASE_H */