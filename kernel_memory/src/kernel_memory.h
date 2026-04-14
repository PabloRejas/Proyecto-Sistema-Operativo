/* 
========================================================
LUCAS: Voy a probar otra opcion, teniendo en cuenta lo de la Guia 
y los consejos de los ayudantes de catedra de hacer nodukaruzacion
Osea separar el código por responsabilidades xd

igualmente te lo  dejo comentado por si cambiamos de idea, o falla  algo
======================================================
#ifndef KERNEL_MEMORY__H_
#define KERNEL_MEMORY_H_

#include <utils/base.h>



typedef struct{
    uint32_t id_segmento;
    uint32_t base;
    uint32_t limite;
} t_segmento;

typedef struct {
    uint32_t bloque;
    uint32_t tamanio;
} t_bloque_swap;


typedef struct {
    uint32_t pid;
   // t_contexto* contexto_de_ejecucion;   el contexto de ejecucion del proceso se guardaria aquì
    char* path_instrucciones;

    t_list* segmentos; // lista de t_segmento*
} t_proceso;

//Variables de kernel_memory.config
extern char* LOG_LEVEL;
extern char* PUERTO_ESCUCHA;
extern uint32_t SEGMENT_MAX_SIZE;
extern char* ALLOCATION_STRATEGY;
extern uint32_t INSTRUCTION_DELAY;
extern uint32_t COMPACTION_DELAY;
extern char* SCRIPTS_BASEPATH;

#endif 
*/