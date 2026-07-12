#ifndef __KM_BASE_H__
#define __KM_BASE_H__

#include <utils/conexion.h>
#include <pthread.h>
#include <utils/base.h>
#include <utils/compartidos/registros.h>
#include <signal.h>


//variables globales
extern t_config *config;
extern int socket_servidor;
extern int socket_swap;
extern int socket_kernel_scheduler;
extern t_dictionary* procesos; //es un diccionario que asocia un PID con cada proceso
extern t_list* memory_sticks;  // es una lista de los Memory Stick conectados al Kernel Memory, cada uno con su ID, tamaño y puntero a la memoria asignada
extern t_list* t_hueco_de_memorias; // es una lista de los huecos de memoria disponibles, cada uno con su base y tamaño
extern uint32_t memoria_total; // el tamaño total de la memoria disponible, que se obtiene sumando el tamaño de todos los Memory Stick conectados al Kernel Memory
extern pthread_mutex_t mutex_procesos;
extern pthread_mutex_t mutex_memoria; // cubre tanto huecos como sticks (siempre se tocan juntos)
extern pthread_mutex_t mutex_bitmap_swap; 
extern uint32_t tamanio_bloque; //del swap
extern uint32_t tamanio_swap_total;
//estructuras del Kernel Memory 
extern char *path_base_scripts; // del config: SCRIPTS_BASEPATH
extern uint32_t tamanio_maximo_segmento; // del config: SEGMENT_MAX_SIZE
//se manejo los bloques de swap como un bitmap, donde cada bit representa un bloque de swap, y su valor indica si el bloque está libre (0) o ocupado (1)
extern t_bitarray* bitmap_swap;
extern char* algoritmo_asignacion; //BEST FIT o WORST FIT, del config: ALLOCATION_STRATEGY
volatile sig_atomic_t* inicializar_señales(void); 
extern int retardo_instruccion; // INSTRUCTION_DELAY
extern int retardo_compactacion; // COMPACTION_DELAY
extern uint32_t puerto_escucha_memory_stick_siguiente; // PUERTO_ESCUCHA_INICIAL_MEMORY_STICK (y luego va incrementando)

typedef struct {
  uint32_t base; // el inicio del hueco de memoria 
  uint32_t tamanio; 
}t_hueco_de_memoria;

typedef struct {
    int socket; 
    uint32_t tamanio; 
    char *puerto_escucha; // para que CPU se pueda conectar al memory stick
    uint32_t ip; // para que CPU se pueda conectar al memory stick
    uint32_t base_global; // el inicio del espacio global
}t_memory_stick;

typedef struct {
    uint32_t id_segmento;
    uint32_t base; 
    uint32_t limite;  //el tamaño del segmento, la ultima direccion la obtengo como base + limite -1
    bool en_swap;             // true cuando está suspendido
    t_list* bloques_swap;  // bloque asignado por swap (válido si en_swap == true)
}t_segmento;

// los registros del proceso
typedef struct {
    Registros registros; // los registros del proceso
    t_list* tabla_segmentos; // es la lista de segmentos del proceso
}t_contexto_Proceso;

typedef struct {
    uint32_t numero_bloque;
    uint32_t tamanio; // para el último bloque que puede no estar completamente lleno
}t_bloque_swap;

typedef struct {
    uint32_t pid; 
    t_contexto_Proceso* contexto_de_ejecucion; 
    char* path_instrucciones; // el path del archivo de pseudocodigo del proceso
    t_list* instrucciones; // la lista de instrucciones del proceso
}t_proceso;

typedef enum {
    ALLOC_OK, // Segmento asignado correctamente
    ALLOC_NEED_COMPACTION, // Sin espacio contiguo, pero si total (Requiere compactación)
    ALLOC_OUT_OF_MEMORY, // Sin espacio suficiente total
    ALLOC_ERROR_PID_NOT_FOUND, // No se encontró el PID del proceso
    ALLOC_STRATEGY_NOT_FOUND, // Estrategia de asignación no reconocida
    ALLOC_NOT_OK // Error general al asignar segmento
} t_alloc_result;

// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~DECLARACION/FIRMA DE FUNCIONES  +~~~+~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

//   CREA UN PROCESO 
// dado un PID y un path, crea un proceso, lee las instrucciones del archivo y guarda el proceso en el diccionario de procesos
t_proceso* crear_proceso(uint32_t pid, char* path);

//OBTENER INSTRUCCION DE LISTA DE INTRUCCIONES DEL PROCESO SEGUN EL PC 
char* obtener_instruccion(uint32_t pid, uint32_t pc);

//REGISTRO DE UN MEMORY STICK dado su fd y tamaño CONECTADO AL KERNEL MEMORY
void registrar_memory_stick(int socket_MS, uint32_t tamanio, uint32_t ip, char *puerto_escucha);

uint32_t calcular_base_global(uint32_t nuevo_tamanio);

//BUSCAR MEMORY STICK CORRESPONDIENTE A UNA DIRECCION LOGICA GLOBAL 
t_memory_stick* buscar_stick(uint32_t direccion_global);

//recibo tamaño del Memory Stick que se conectò
uint32_t recibir_tamanio_ms(int socket);

//envio contexto ejecucion del proceso solicitado por CPU
void enviar_contexto(int socket, Paquete* paquete);

//envio instruccion solicitada por CPU
void enviar_instruccion(int socket, Paquete* paquete);

//actualizo el contexto de ejecucion del proceso en el diccionario de procesos del Kernel Memory con el contexto actualizado recibido por la CPU
void actualizar_contexto(Paquete* paquete);

//Algoritmos de asignacion de segmentos en memoria real, recibe el tamaño del segmento a asignar 
t_hueco_de_memoria* buscar_best_fit(uint32_t tamanio);

t_hueco_de_memoria* buscar_worst_fit(uint32_t tamanio);

//en el caso que los huecos sean contiguos, los une en uno solo
//FUNCION MUY IMPORTANTE, se debe llamar cada vez que se libera un segmento o se registra un nuevo Memory Stick, para mantener la lista de huecos de memoria actualizada y consolidada, evitando fragmentacion externa
void consolidar_huecos(); 

//ordena la lista de huecos por su base global, de menor a mayor para facilitar la consolidacion de huecos contiguos
bool ordenar_por_base_huecos(void* baseMS1, void* baseMS2);

//(SIN TOMAR MUTEX)calculo el tamaño total de memoria libre sumando el tamaño de cada hueco de memoria disponible 
uint32_t calcular_memoria_total_libre(void);
//-----------------LECTURA/ESCRITURA--------------------------//

// ESCRITURA DE DATOS EN MEMORIA
// Retorna true si se pudo escribir correctamente o false si hubo SEG_FAULT
bool escribir_memoria(uint32_t pid, uint32_t direccion_logica, void* bytes_a_escribir, uint32_t tamanio);

//LECTURA DE DATOS EN MEMORIA
// Retorna un puntero mallocado con los bytes que se leyeron o null si hubo SEG_FAULT
void* leer_memoria(uint32_t pid, uint32_t direccion_logica, uint32_t tamanio, bool* seg_fault);


//Calculo el tamaño total de memoria principal/fisica y se lo envio al Kernel Scheduler
void avisar_tamanio_total(int socket_kernel_scheduler);

void manejar_desconexion_memory_stick(int socket_ms);
//~~~~~~~~~~~~~~~~~~~~~~~CREACION DE SEGMENTO ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

//creo un segmento para un proceso dado su PID, el ID del segmento y su tamaño, calculo la base global del segmento a crear, lo agrego a la tabla de segmentos del proceso y actualizo la lista de huecos de memoria disponibles
t_alloc_result crear_segmento(uint32_t pid, uint32_t id_segmento, uint32_t tamanio);

//elimino un segmento de un proceso dado su PID y el ID del segmento a eliminar, lo elimino de la tabla de segmentos del proceso y actualizo la lista de huecos de memoria disponibles
bool eliminar_segmento(uint32_t pid, uint32_t id_segmento);

//libera el espacio físico ocupado por un segmento y genera el hueco correspondiente, además de eliminar el segmento de la tabla de segmentos del proceso
void liberar_segmento_fisico(t_segmento* segmento);

//(CON MUTEX)Calculo el tamaño total de memoria libre sumando el tamaño de cada hueco de memoria disponible
uint32_t memoria_total_libre();

//-----------------FUNCIONES PARA LA COMPACTACION------------------------//

//realiza la compactacion de memoria, moviendo los segmentos para que queden contiguos y consolidando los huecos de memoria resultantes, actualizando las bases globales de los segmentos movidos y la lista de huecos de memoria disponibles
void realizar_compactacion(void);

//-----------FUNCIONES DE SWAPPING Y MANEJO DE MEMORIA VIRTUAL---------------//
// Suspende un proceso, copiando sus segmentos a SWAP y liberando su espacio en memoria principal.
void suspender_proceso(uint32_t pid);
// Restaura un proceso suspendido, recuperando sus segmentos desde SWAP y reservando espacio en memoria principal.
void desuspender_proceso(uint32_t pid);
// Suspende un segmento, copia su contenido a SWAP bloque por bloque
// y luego libera el espacio ocupado en memoria principal.
void suspender_segmento(t_segmento* segmento);

// Restaura un segmento suspendido, reserva espacio en memoria principal
// y recupera su contenido desde SWAP.
void restaurar_segmento(t_segmento* segmento);

// Envía una cantidad de bytes desde memoria principal hacia un bloque de SWAP.
void enviar_bloque_a_swap(uint32_t bloque, uint32_t direccion_fisica, uint32_t bytes);

// Recupera una cantidad de bytes desde un bloque de SWAP hacia memoria principal.
void recuperar_bloque_de_swap(uint32_t bloque, uint32_t direccion_fisica, uint32_t bytes);

// Libera el espacio físico ocupado por un segmento y genera el hueco correspondiente.
void liberar_segmento_fisico(t_segmento* segmento);

// Busca un hueco libre y asigna memoria física para el segmento.
bool asignar_segmento_fisico(t_segmento* segmento);

// Marca un bloque de SWAP como libre dentro del bitmap.
void liberar_bloque_swap(uint32_t numero_bloque);

// Espera la confirmación de SWAP luego de una operación de escritura.
void recibir_ok_swap(void);

// Busca un bloque libre en el bitmap de SWAP, lo reserva 
bool obtener_bloque_swap_libre(uint32_t* numero_bloque);

// Busca un hueco de memoria disponible que pueda alojar un segmento del tamaño solicitado, utilizando la estrategia de asignación configurada (Best Fit o Worst Fit).
t_hueco_de_memoria* buscar_hueco(uint32_t tamanio);

//elimina un hueco de memoria de la lista de huecos disponibles, dado su base y tamaño, y lo libera para que pueda ser asignado a un segmento o a un nuevo Memory Stick
void eliminar_hueco(t_hueco_de_memoria* hueco);

//libera toda la memoria ocupada por un proceso, incluyendo sus segmentos en memoria física y bloques en swap, y lo elimina del diccionario de procesos
void finalizar_proceso(uint32_t pid) ;

void desregistrar_memory_stick(int socket_descriptor);
//-----------------FUNCIONES DE LIBERACION DE MEMORIA------------------------//

//Liberacion de memoria de un proceso
void destruir_proceso(void* proceso);
//liberacion de memoria de todos los procesos del diccionario de procesos
void liberar_procesos();
//liberacion de memoria de un memory_stick
void destruir_memory_stick(void* memory_stick);

void avisar_bsod_a_modulos(void);
//void mock_crear_proceso(uint32_t pid, char* path);

#endif
