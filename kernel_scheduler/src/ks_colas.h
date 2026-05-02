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

void inicializar_colas(void);
void destruir_colas(void);

void agregar_a_new(t_proceso *proceso);
void agregar_a_ready(t_proceso *proceso);
void agregar_a_blocked(t_proceso *proceso);
t_proceso *sacar_de_ready(void);
t_proceso *sacar_de_exec(char *cpu_id);
t_proceso *sacar_de_new(void);
void asignar_a_exec(char *cpu_id, t_proceso *proceso);

#endif
