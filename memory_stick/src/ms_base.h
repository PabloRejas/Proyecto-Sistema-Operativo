#ifndef MS_BASE_H
#define MS_BASE_H

#include "../../utils/src/utils/conexion.h"
#include <pthread.h>
#include "../../utils/src/utils/base.h"


//Variables globales 
extern t_config *config;



void operacion_escribir(int socket, Paquete* paquete);

void operacion_leer(int socket, Paquete* paquete);

void atender_cliente_ms(int socket_descriptor);

void* thread_atender_cliente_ms(void* arg);

// queda mas ordenado como la estructura que nos dio lucas en el kernel memory con un base_h y base_c

//#include "/utils/src/utils/conexion.h"
//#include <pthread.h>

#endif  
