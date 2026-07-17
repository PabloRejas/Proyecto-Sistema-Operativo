#ifndef __KM_CONEXIONES_H__
#define __KM_CONEXIONES_H__

#include "km_base.h"
//VARIABLES GLOBALES 
extern int socket_kernel_scheduler; //necesario para avisar al Kernel Scheduler que se dispone de mas memoria

bool atender_cliente(int socket_descriptor);
void* thread_atender_cliente(void *arg);
bool enviar_paquete_seguro(int socket, Paquete *paquete);

#define enviar_paquete(socket, paquete) enviar_paquete_seguro(socket, paquete)

#endif