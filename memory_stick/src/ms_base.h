#ifndef MS_BASE_H
#define MS_BASE_H

#include "../../utils/src/utils/conexion.h"
#include <pthread.h>
#include "../../utils/src/utils/base.h"


//Variables globales 
extern t_config *config;



//DECLARACION/FIRMA DE FUNCIONES
void enviar_tamanio_memory_stick(int puerto_escucha, uint32_t tamanio);

// No implementada del todo
void operacion_escribir(int socket, Paquete *paquete);

// No implementada del todo
void operacion_leer(int socket, Paquete *paquete);


// queda mas ordenado como la estructura que nos dio lucas en el kernel memory con un base_h y base_c

//#include "/utils/src/utils/conexion.h"
//#include <pthread.h>

#endif  
