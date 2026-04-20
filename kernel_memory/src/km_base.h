#ifndef __KM_BASE_H__
#define __KM_BASE_H__

#include "../../utils/src/utils/conexion.h"
#include <pthread.h>

//variables globales
extern t_config *config;
extern int socket_servidor;

//estructuras del Kernel Memory 

typedef struct {
  uint32_t base; // el inicio del hueco de memoria 
  uint32_t tamanio; //el tamaño del hueco de memoria 
}t_hueco_de_memoria;



typedef struct {
    uint32_t id; //el ID del Memory Stick
    uint32_t tamanio; //el tamaño del Memory Stick
    void* memoria;  //puntero a la memoria asignada
    uint32_t base_global; // el inicio del espacio global

}t_memoria_stick;


 
typedef struct {
    uint32_t id_segmento; //el ID del segmento
    uint32_t base; //el inicio del segmento
    uint32_t limite;  //el tamaño del segmento, la ultima direccion la obtengo como base + limite -1
  
}t_segmento;

// los registros del proceso

//OPINION: deberian ir la estructura en el utils, ya que es comun al CPU, y facilitaria la serializacion
typedef struct {

    uint32_t pc;

    union {
        uint8_t ax;
        uint32_t eax;
    };
    union {
        uint8_t bx;
        uint32_t ebx;
    };
    union {
        uint8_t cx;
        uint32_t ecx;
    };
    union {
        uint8_t dx;
        uint32_t edx;
    };
    uint32_t si, di;

} Registros;



typedef struct 
{
    Registros registros; // los registros del proceso
    t_list* tabla_segmentos; // es la lista de segmentos del proceso
}t_contexto_de_ejecucion_Proceso;


//contiene la informacion del bloque
typedef struct {
    uint32_t numero_bloque; //el numero del bloque del swap
    uint32_t tamanio; //el tamaño del bloque

}t_bloque_swap;


typedef struct 
{
    uint32_t pid; // es el ID del proceso
    t_contexto_de_ejecucion_Proceso* contexto_de_ejecucion; 
    char* path_instrucciones; // el path del archivo de pseudocodigo del proceso
    t_list* instrucciones;
}t_proceso;


/*
lucas:Una cosa que vi es que la memoria no es propia de KM
viene dinamicamente de los MS que se conectan al kernel atraves de la conexion
asi que no hay struct t_kernel_memory 

igual eso lo que entendi yo xd

pablo: sis, el Memory Stick se encarga de reservar la memoria 
*/

#endif

