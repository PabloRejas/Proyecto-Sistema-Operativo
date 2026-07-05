#ifndef __KS_BASE_H__
#define __KS_BASE_H__
#include <semaphore.h>

#include "../../utils/src/utils/conexion.h"
#include <pthread.h>
#include <utils/base.h>
#include <commons/collections/dictionary.h>

extern t_config *config;
extern int socket_servidor;
extern int socket_kernel_memory;

//lucas: para planificacion
extern char *planificador_algoritmo;
extern uint32_t quantum_rr;
extern t_dictionary *lista_mutexes;

//lucas(6/6): se lee de SUSPENSION_TIMEOUT del config, lo usa el timer 
extern uint32_t suspension_timeout;
#endif