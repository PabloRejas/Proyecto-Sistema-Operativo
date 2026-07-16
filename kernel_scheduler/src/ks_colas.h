#ifndef __KS_COLAS_H__
#define __KS_COLAS_H__

#include "ks_proceso.h"
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>
#include <pthread.h>

extern t_list *cola_new;   // lucas: puntero porque uso de la commons list_create() que hace un malloc() internamente
extern t_list *cola_ready; // lucas: t_list para poder enlazar con list_add()
extern t_list *cola_blocked;

extern t_dictionary *procesos_en_exec; // lucas: para busqueda directa, asi evitamos recorrer la lista

extern pthread_mutex_t mutex_cola_new; // lucas: mutex para evitar que entre hilos se esten pisando
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_blocked;
extern pthread_mutex_t mutex_exec;

extern t_list *colas_ready_cmn; //una cola por prioridad
extern char **algoritmos_por_cola;
extern uint32_t cantidad_colas_cmn; //en si cuantas prioridades validas hay

//lucas(8/5): necesario para multi-cpu en planificador_corto_plazo
typedef struct{
    int id_cpu;
    int socket_datos;
    int socket_interrupcion;
    bool esperando_memoria;
} t_cpu_info;

//lucas(8/5): la lista de todaas las CPUs que estan vivas, sin importar si estan ocupadas o libres
//ojo esto es disitnto a procesos_en_exec, esa solo trakeamos las CPUs que tienen un prceso adentro
extern t_list *cpus_conectadas;
extern pthread_mutex_t mutex_cpus_conectadas; //lucas(8/5):porque dos hilos pueden tocas la lista al mismo tiempo

void inicializar_colas(void);
void destruir_colas(void);

void inicializar_colas_cmn(t_config *config);
void agregar_a_ready_cmn(t_proceso *proceso); //lucas(27/5): lo va a usar el largo plazo cuando PLANIFICATION_ALGORITHM=CMN xd
t_proceso *sacar_de_cmn(void);

void agregar_a_new(t_proceso *proceso);
void agregar_a_ready(t_proceso *proceso);
void agregar_a_blocked(t_proceso *proceso);
t_proceso *sacar_de_ready(void);
t_proceso *sacar_de_exec(char *cpu_id);
t_proceso *sacar_de_new(void);
void asignar_a_exec(char *cpu_id, t_proceso *proceso);

void registrar_cpu(int id_cpu, int socket_datos);
t_cpu_info *cpu_info_por_id(int id_cpu);
bool cpu_esta_libre(int id_cpu);
t_proceso *buscar_en_blocked_por_pid(uint32_t pid);
//~~~~~~~~~~~~~~~~~ (26/5) IOS CONECTADAS ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//lucas(26/5): igual q t_cpu_info pero para los IOS (STIND/STOUT/SLEEP)
typedef struct{
    char *nombre; //la idea es guardar aca stind,stdout, sleep q viene en el handshake
    int socket_datos; //y por aca le mando las peticiones al modulo IO despues
} t_io_info;

extern t_list *ios_conectadas; //basicamente hagio lo mismo que hice con la cpu pero para la io
extern pthread_mutex_t mutex_ios_conectadas;
void registrar_io(char *nombre, int socket_datos);

t_proceso *proceso_en_exec(int id_cpu);
t_proceso *sacar_de_blocked_por_pid(uint32_t pid);

//lucas(4/6): busca un proceso por PID en TODAS las colas (NEW, READY/CMN, BLOCKED, EXEC)
t_proceso *buscar_proceso_por_pid(uint32_t pid);
//lucas(4/6): si el proceso esta en READY-CMN, lo saca de la cola vieja y lo mte en la nueva
void mover_proceso_de_cola_cmn(t_proceso *proceso, uint32_t prioridad_anterior);

extern t_list *cola_susp_blocked;
extern pthread_mutex_t mutex_susp_blocked;

void agregar_a_susp_blocked(t_proceso *proceso);

extern t_list *cola_susp_ready;
extern pthread_mutex_t mutex_susp_ready;

void agregar_a_susp_ready(t_proceso *proceso);
t_proceso *sacar_de_susp_blocked_por_pid(uint32_t pid);
t_proceso *sacar_de_susp_ready_por_pid(uint32_t pid);

void registrar_socket_interrupciones(uint32_t id_cpu, int socket_interrupciones);
extern pthread_mutex_t mutex_colas_cmn;

extern t_list *cola_pendientes_creacion_km;
extern pthread_mutex_t mutex_pendientes_creacion_km;
void agregar_a_pendientes_creacion_km(t_proceso *proceso);
t_proceso *sacar_de_pendientes_creacion_km_por_pid(uint32_t pid);

#endif