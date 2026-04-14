#ifndef __KM_BASE_H__
#define __KM_BASE_H__

#include "../../utils/src/utils/conexion.h"
#include <pthread.h>

//variables globales
extern t_config *config;
extern int socket_servidor;

/*
Una cosa que vi es que la memoria no es propia de KM
viene dinamicamente de los MS que se conectan al kernel atraves de la conexion
asi que no hay struct t_kernel_memory 

igual eso lo que entendi yo xd
*/

#endif

