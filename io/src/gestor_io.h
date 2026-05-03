#pragma once
#include <utils/base.h>
#include <utils/conexion.h>

// Atributos de configuracion
//extern const char* LOG_LEVEL;
//extern const char* IP_KERNEL_SCHEDULER;
//extern const char* PUERTO_KERNEL_SCHEDULER;

// Variables globales
extern t_config* io_config;
extern int socket_kernel_scheduler;
extern char* tipo_io;
extern void (*ejecutar_io)(Paquete*);