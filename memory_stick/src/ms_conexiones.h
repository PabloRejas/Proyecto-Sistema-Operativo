#ifndef MS_CONEXIONES_H
#define MS_CONEXIONES_H

#include "ms_inicializar.h"

void asignar_socket_servidor(t_memory_stick_config* memory_stick, int socket_servidor);
void ms_conectar_cpu();// inicio servidor
void ms_conectar_kernel_memory(t_memory_stick_config* memory_stick);

void *atender_cliente(void *arg);

#endif
