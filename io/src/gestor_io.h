#pragma once

#include <commons/string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <commons/temporal.h>

#include<stdlib.h> // EXIT_FAILURE
#include<string.h> // strdup


// Atributos de configuracion
extern const char* LOG_LEVEL;
extern const char* IP_KERNEL_SCHEDULER;
extern const char* PUERTO_KERNEL_SCHEDULER;

// Variables globales
extern t_config* io_config;
extern char* config_path_io;
extern char* tipo_io;