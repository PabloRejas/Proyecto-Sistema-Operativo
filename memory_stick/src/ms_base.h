#ifndef MS_BASE_H
#define MS_BASE_H

#include "../../utils/src/utils/conexion.h"
#include <pthread.h>
#include "../../utils/src/utils/base.h"


//Variables globales 
extern t_config *config;



void operacion_escribir(int socket, Paquete* paquete);

void operacion_leer(int socket, Paquete* paquete);

void atender_kernel_memory(int socket_km);
void atender_cpu(int socket_cpu);

void* thread_atender_cpu(void* arg);   
void* thread_atender_km(void* arg);    
// queda mas ordenado como la estructura que nos dio lucas en el kernel memory con un base_h y base_c

//#include "/utils/src/utils/conexion.h"
//#include <pthread.h>

#endif  
