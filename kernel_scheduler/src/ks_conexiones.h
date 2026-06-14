#ifndef __KS_CONEXIONES_H__
#define __KS_CONEXIONES_H__

#include "ks_base.h"

int conectar_kernel_memory(void);
void atender_cliente(int socket_descriptor);
void* thread_atender_cliente(void *arg);

void iniciar_servidor_kernel_scheduler(void);

//lucas(13/6): hilo q escucha lo q nos manda el KM (antes NADIE leia ese socket xd)
void *atender_kernel_memory(void *sin_uso);
//lucas(13/6): voy a meter mutex porq enviar_paquete son 3 send()
bool enviar_a_kernel_memory(Paquete *paquete);

#endif