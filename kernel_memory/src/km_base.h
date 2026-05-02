#ifndef __KM_BASE_H__
#define __KM_BASE_H__

#include <utils/conexion.h>
#include <pthread.h>
#include <utils/base.h>
#include <utils/compartidos/registros.h>


//variables globales
extern t_config *config;
extern int socket_servidor;
extern t_dictionary* procesos; //es un diccionario que asocia un PID con cada proceso
extern t_list* memory_sticks;  // es una lista de los Memory Stick conectados al Kernel Memory, cada uno con su ID, tamaño y puntero a la memoria asignada
extern t_list* t_hueco_de_memorias; // es una lista de los huecos de memoria disponibles, cada uno con su base y tamaño
extern uint32_t memoria_total; // el tamaño total de la memoria disponible, que se obtiene sumando el tamaño de todos los Memory Stick conectados al Kernel Memory
//estructuras del Kernel Memory 
extern char *path_base_scripts; // del config: SCRIPTS_BASEPATH

typedef struct {
  uint32_t base; // el inicio del hueco de memoria 
  uint32_t tamanio; //el tamaño del hueco de memoria 
}t_hueco_de_memoria;



typedef struct {
    int socket; //el ID del Memory Stick
    uint32_t tamanio; //el tamaño del Memory Stick
    void* memoria;  //puntero a la memoria asignada
    uint32_t base_global; // el inicio del espacio global

}t_memory_stick;


 
typedef struct {
    uint32_t id_segmento; //el ID del segmento
    uint32_t base; //el inicio del segmento
    uint32_t limite;  //el tamaño del segmento, la ultima direccion la obtengo como base + limite -1
  
}t_segmento;

// los registros del proceso






typedef struct 
{
    Registros registros; // los registros del proceso
    t_list* tabla_segmentos; // es la lista de segmentos del proceso
}t_contexto_Proceso;


//contiene la informacion del bloque
typedef struct {
    uint32_t numero_bloque; //el numero del bloque del swap
    uint32_t tamanio; //el tamaño del bloque

}t_bloque_swap;


typedef struct 
{
    uint32_t pid; // es el ID del proceso
    t_contexto_Proceso* contexto_de_ejecucion; 
    char* path_instrucciones; // el path del archivo de pseudocodigo del proceso
    t_list* instrucciones; // la lista de instrucciones del proceso
}t_proceso;


//DECLARACION/FIRMA DE FUNCIONES


//   CREA UN PROCESO 
// dado un PID y un path, crea un proceso, lee las instrucciones del archivo y guarda el proceso en el diccionario de procesos
t_proceso* crear_proceso(uint32_t pid, char* path);


//OBTENER UNA INSTRUCCION DE LA LISTA DE INTRUCCIONES DEL PROCESO SEGUN EL PC 
char* obtener_instruccion(uint32_t pid, uint32_t pc);


//REGISTRO DE UN MEMORY STICK dado su fd y tamaño CONECTADO AL KERNEL MEMORY
void registrar_memory_stick(int socket_MS, uint32_t tamanio);


//bueno, el nombre lo dice xd calcula la base global del nuevo Memory Stick a registrar, sumando el tamaño de los Memory Stick ya registrados
uint32_t calcular_base_global(uint32_t nuevo_size);


//BUSCAR EL MEMORY STICK CORRESPONDIENTE A UNA DIRECCION LOGICA GLOBAL 
t_memory_stick* buscar_stick(uint32_t direccion_global);


//recibo el tamaño del Memory Stick que se conectò
uint32_t recibir_tamanio_ms(int socket);

//envio el contexto de ejecucion del proceso solicitado por la CPU
void enviar_contexto(int socket, Paquete* paquete);

//envio la instruccion que me fue solicitada por la CPU
void enviar_instruccion(int socket, Paquete* paquete);


//actualizo el contexto de ejecucion del proceso en el diccionario de procesos del Kernel Memory con el contexto actualizado recibido por la CPU
void actualizar_contexto(Paquete* paquete);


//-----------------LECTURA/ESCRITURA--------------------------//

// ESCRITURA DE DATOS EN MEMORIA
u_int64_t escribir_memoria(uint32_t direccion_logica, uint32_t tamanio);

//LECTURA DE DATOS EN MEMORIA
u_int64_t leer_memoria(uint32_t direccion_logica, uint32_t tamanio);



//Calculo el tamaño total de memoria principal/fisica y se lo envio al Kernel Scheduler
void avisar_tamanio_total(int socket_kernel_scheduler);

//CREACION DE SEGMENTO

//creo un segmento para un proceso dado su PID, el ID del segmento y su tamaño, calculo la base global del segmento a crear, lo agrego a la tabla de segmentos del proceso y actualizo la lista de huecos de memoria disponibles
void crear_segmento(uint32_t pid, uint32_t id_segmento, uint32_t tamanio);

//elimino un segmento de un proceso dado su PID y el ID del segmento a eliminar, lo elimino de la tabla de segmentos del proceso y actualizo la lista de huecos de memoria disponibles
void eliminar_segmento(uint32_t pid, uint32_t id_segmento);

//Calculo el tamaño total de memoria libre sumando el tamaño de cada hueco de memoria disponible
uint32_t memoria_total_libre();



//-----------------FUNCIONES DE LIBERACION DE MEMORIA------------------------//

//Liberacion de memoria de un proceso
void destruir_proceso(void* proceso);

//liberacion de memoria de todos los procesos del diccionario de procesos
void liberar_procesos();

//liberacion de memoria de un memory_stick
void destruir_memory_stick(void* memory_stick);

/*
lucas:Una cosa que vi es que la memoria no es propia de KM
viene dinamicamente de los MS que se conectan al kernel atraves de la conexion
asi que no hay struct t_kernel_memory 

igual eso lo que entendi yo xd

pablo: sis, el Memory Stick se encarga de reservar la memoria 
*/

#endif

