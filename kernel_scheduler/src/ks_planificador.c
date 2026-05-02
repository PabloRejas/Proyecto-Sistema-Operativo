#include "ks_planificador.h"
#include "ks_colas.h"
#include <unistd.h> //para el usleep xd


void cambiar_estado_proceso(t_proceso *proceso, estado_proceso nuevo_estado) {
    if (proceso == NULL) return; //para evitar que se rompa con null

    estado_proceso estado_anterior = proceso->estado;//primeroo guardamos antes de pisarlo para el log xd
    proceso->estado = nuevo_estado; 

    log_info(logger, "## (%u) Pasa del estado %s al estado %s",
             proceso->pid,
             estado_a_string(estado_anterior),
             estado_a_string(nuevo_estado));
}

//un hilo aparte que se va a dedicar moverse entre colas
static void *bucle_planificador(void *arg) { //no creo que lo usemos en otro lado
    (void)arg; //pthread_create me exigia void*(*)(void*), pero no usamos arg xd, igual creo que se ouede mejorar

    while (1) {
        planificar_largo_plazo(); 
        planificar_corto_plazo();   
        usleep(50000); //50ms para que no se coma la CPU al pedo, igual en el tp no se emnciona ningun valor 
    }
    return NULL;
}
//la llama el main una sola vez para arrancar el planificador aparte, en otro hilo
void iniciar_hilo_planificador(void) {
    pthread_t hilo_planificador;
    pthread_create(&hilo_planificador, NULL, bucle_planificador, NULL);
    pthread_detach(hilo_planificador);  //le decimos al sistema que se libere solo cuando termine, no vamos a hacer join (igual el while(1) nunca termina xd)
    log_info(logger, "Hilo planificador iniciado"); //para el debugging nomas
}


void planificar_largo_plazo(void) {
    t_proceso *proceso = sacar_de_new(); //hay alguien esperando a ser atendido?????
    if (!proceso) return;  // nop, entonces salimos

    cambiar_estado_proceso(proceso, ESTADO_READY); 
    agregar_a_ready(proceso);  
}

void planificar_corto_plazo(void) {
    //por completar
}


void asignar_proceso_a_cpu(int cpu_id, t_proceso *proceso) {
    cambiar_estado_proceso(proceso, ESTADO_EXEC); 

    char clave_cpu[16];
    snprintf(clave_cpu, 16, "%d", cpu_id); 
    dictionary_put(procesos_en_exec, clave_cpu, proceso);  
}