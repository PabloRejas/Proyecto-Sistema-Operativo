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

// ~~~~~~~~~~~~~~~~~~~~~~~~ HILO DEL PLANIFICADPR ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~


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


// ~~~~~~~~~~~~~~~~~~~~~~~~ P. LARHO PLAZO ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~+~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~


void planificar_largo_plazo(void) {
    t_proceso *proceso = sacar_de_new(); //hay alguien esperando a ser atendido?????
    if (!proceso) return;  // nop, entonces salimos

    cambiar_estado_proceso(proceso, ESTADO_READY); 
    agregar_a_ready(proceso);  
}

//~~~~~~~~~~~~~~~~~~~~~~~~~~~ P. CORTO PLAZO ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~


/*
[AUN EN DESARROLLO] lucas: despues lo continuo bien

//decide que proceso ejecutar segun el algorimo
t_proceso *elegir_siguiente_de_ready(void) {
    if (strcmp(planificador_algoritmo, "FIFO") == 0
     || strcmp(planificador_algoritmo, "RR") == 0) {
        return sacar_de_ready();  
    }

    return NULL; 
}

*/

void planificar_corto_plazo(void) {

    /* [AUN EN DESARROLLO] lucas: me ire a dormir que ya es muy tarde veo si lo continuo el Jueves


    if (!cpus_conectadas || list_is_empty(cpus_conectadas)) return; //si no hay CPUs no hay nada que hacer, ni modo

    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu_info *cpu = list_get(cpus_conectadas, i);

        //convertimos el cpu_id a string porque el dictionary de commons usa strings como key
        char clave_cpu[16];
        sprintf(clave_cpu, 16, "%d", cpu->cpu_id); ///creo que se puede mejorar, incluso probar con string_itoa , string_from_format 
                                                    //queson de la commons/string.h  xd

        if (dictionary_has_key(procesos_en_exec, clave_cpu)) continue; 

        t_proceso *proceso = elegir_siguiente_de_ready();
        if (!proceso) break; //pensar que si READY esta vacio ya no tiene sentido seguir mirando las otras CPUs

        asignar_proceso_a_cpu(cpu->cpu_id, proceso);

        Paquete paquete_envio_pid;
        crear_paquete(&paquete_envio_pid, DEVOLVER_PID);
        buffer_agregar_uint32(&paquete_envio_pid.payload, proceso->pid);
        enviar_paquete(cpu->socket_fd, &paquete_envio_pid);
        liberar_paquete(&paquete_envio_pid);
    } */
}


void asignar_proceso_a_cpu(int cpu_id, t_proceso *proceso) {
    cambiar_estado_proceso(proceso, ESTADO_EXEC); 

    char clave_cpu[16];
    snprintf(clave_cpu, 16, "%d", cpu_id); 
    dictionary_put(procesos_en_exec, clave_cpu, proceso);  
}