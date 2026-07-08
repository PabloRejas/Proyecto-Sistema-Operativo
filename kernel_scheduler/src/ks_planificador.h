#ifndef KS_PLANIFICADOR_H
#define KS_PLANIFICADOR_H
#include "ks_proceso.h"

void iniciar_hilo_planificador(void); //para el main :P

//para el planificador en si
void planificar_largo_plazo(void);
void planificar_corto_plazo(void);
void cambiar_estado_proceso(t_proceso *proceso, estado_proceso nuevo_estado);
void asignar_proceso_a_cpu(int cpu_id, t_proceso *proceso);
//t_proceso *elegir_siguiente_de_ready(void); //fifo o rr segun config
void iniciar_temporizador_quantum(uint32_t id_cpu, uint32_t pid, uint32_t prioridad);

//para compactacion en si
extern bool flag_planificacion_pausada;

void inicializar_compactacion(void);
void desalojar_todas_las_cpus(void);
void esperar_que_se_desalojen_todas(void);
void registrar_cpu_desalojada(t_proceso *proceso); //la llama el case FIN_QUANTUM
void replanificar_procesos_desalojados(void);
//void encolar_al_principio_ready(t_proceso *proceso);//usa list_add_in_index(cola_ready, 0, p)

extern bool desalojo_entre_colas;
void evaluar_desalojo_por_prioridad(t_proceso *recien_llegado);

//lucas(6/6): finaliza todos los procesos del sistema con el motivo dado (BSOD, etc...)
void finalizar_todos_los_procesos_con(const char *motivo);

//lucas(6/6): arranca un hilo timer al entrr un proceso a BLOCK, si sigue ahi despues
//de SUSPENSION_TIMEOUT, lo mueve a SUSP. BLOCKED
void iniciar_temporizador_suspension(uint32_t pid);

//lucas(6/6): la llama el case ESPACIO_LIBRE, ordena y des-suspende procesos de cola_susp_ready
void intentar_desuspender_procesos(void);

void continuar_proceso_en_cpu(int id_cpu, uint32_t pid);
#endif
