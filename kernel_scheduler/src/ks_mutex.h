#ifndef __KS_MUTEX_H__
#define __KS_MUTEX_H__

#include "ks_proceso.h"

//mutex de USUARIO
void mutex_init(const char *nombre);
bool mutex_lock(const char *nombre, t_proceso *proceso_solicitante);
t_proceso *mutex_unlock(const char *nombre, uint32_t pid_que_libera);

#endif