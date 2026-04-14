#ifndef __KM_CONEXIONES_H__
#define __KM_CONEXIONES_H__

#include "km_base.h"

void atender_cliente(int socket_descriptor);
void* thread_atender_cliente(void *arg);

#endif