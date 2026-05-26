#ifndef KS_PLANIFICADOR_H
#define KS_PLANIFICADOR_H
#include "ks_proceso.h"

void iniciar_hilo_planificador(void); //para el main :P

//para el planificador en si
void planificar_largo_plazo(void);
void planificar_corto_plazo(void);
void cambiar_estado_proceso(t_proceso *proceso, estado_proceso nuevo_estado);
void asignar_proceso_a_cpu(int cpu_id, t_proceso *proceso);
t_proceso *elegir_siguiente_de_ready(void); //fifo o rr segun config 
void iniciar_temporizador_quantum(uint32_t id_cpu, uint32_t pid);

#endif