#ifndef __KS_CONEXIONES_H__
#define __KS_CONEXIONES_H__

#include "ks_base.h"

int conectar_kernel_memory(void);
void atender_cliente(int socket_descriptor);
void* thread_atender_cliente(void *arg);

void iniciar_servidor_kernel_scheduler(void);

#endif