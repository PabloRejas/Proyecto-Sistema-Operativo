#include "ks_colas.h"

// lucas: inicializamos porque me llenaba de datos basura al no llamar todavia list_create()
t_list *cola_new = NULL;
t_list *cola_ready = NULL;
t_list *cola_blocked = NULL;

t_dictionary *procesos_en_exec = NULL;

pthread_mutex_t mutex_cola_new;
pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_blocked;
pthread_mutex_t mutex_exec;

void inicializar_colas(void){
    cola_new = list_create();
    cola_ready = list_create();
    cola_blocked = list_create();
    procesos_en_exec = dictionary_create();

    pthread_mutex_init(&mutex_cola_new, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_blocked, NULL);
    pthread_mutex_init(&mutex_exec, NULL);
}
// lucas: la logica que uso es darle acceso a un hilo, que haga lo te deba de hacer, y despues sacarle el permiso para que otro hilo tenga acceso
void agregar_a_new(t_proceso *proceso){
    pthread_mutex_lock(&mutex_cola_new); // lucas: solo un hilo accede a la cola
    list_add(cola_new, proceso);
    pthread_mutex_unlock(&mutex_cola_new); // lucas: libero para que otro hilo lo pueda usar
}

void agregar_a_ready(t_proceso *proceso){
    proceso->estado = ESTADO_READY; // lucas: mutex solo va a proteger la cola, no el proceso
    pthread_mutex_lock(&mutex_cola_ready);
    list_add(cola_ready, proceso);
    pthread_mutex_unlock(&mutex_cola_ready);
}

void agregar_a_blocked(t_proceso *proceso){
    proceso->estado = ESTADO_BLOCKED;
    pthread_mutex_lock(&mutex_cola_blocked);
    list_add(cola_blocked, proceso);
    pthread_mutex_unlock(&mutex_cola_blocked);
}

t_proceso *sacar_de_ready(void){
    pthread_mutex_lock(&mutex_cola_ready);
    t_proceso *p = list_remove(cola_ready, 0);
    pthread_mutex_unlock(&mutex_cola_ready);
    return p;
}

void asignar_a_exec(char *cpu_id, t_proceso *proceso){
    pthread_mutex_lock(&mutex_exec);
    dictionary_put(procesos_en_exec, cpu_id, proceso);
    pthread_mutex_unlock(&mutex_exec);
}

t_proceso *sacar_de_exec(char *cpu_id){
    pthread_mutex_lock(&mutex_exec);
    t_proceso *p = dictionary_remove(procesos_en_exec, cpu_id);
    pthread_mutex_unlock(&mutex_exec);
    return p;
}

t_proceso *sacar_de_new(void){
    pthread_mutex_lock(&mutex_cola_new);
    
    //Agrego validacion para evitar que intente sacar un proceso de una cola vacia, lo cual causaba un error al intentar acceder a un proceso inexistente
    if (list_is_empty(cola_new)) {
        pthread_mutex_unlock(&mutex_cola_new);
        return NULL; // No hay procesos en la cola new
    }
    
    t_proceso *p = list_remove(cola_new, 0);
    pthread_mutex_unlock(&mutex_cola_new);
    return p;
}

void destruir_colas(void){
    list_destroy_and_destroy_elements(cola_new, (void *)destruir_proceso); //lucas: ya que list_destroy no liberaba los elementos de la lista
    list_destroy_and_destroy_elements(cola_ready, (void *)destruir_proceso);
    list_destroy_and_destroy_elements(cola_blocked, (void *)destruir_proceso);
    dictionary_destroy_and_destroy_elements(procesos_en_exec, (void *)destruir_proceso);
    pthread_mutex_destroy(&mutex_cola_new);
    pthread_mutex_destroy(&mutex_cola_ready);
    pthread_mutex_destroy(&mutex_cola_blocked);
    pthread_mutex_destroy(&mutex_exec);
}