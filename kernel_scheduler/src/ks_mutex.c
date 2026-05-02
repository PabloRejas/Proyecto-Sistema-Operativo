#include "ks_mutex.h"
#include <commons/collections/queue.h> 
#include <commons/collections/dictionary.h>

typedef struct {
    char *nombre;
    int dueno_pid;  //PID del que lo tiene, o -1 si esta libre xd
    t_queue *espera; 
} t_mutex;

//crea un mutex nuevo con ese nombre. si ya existe no hace nada *no hace nada*
void mutex_init(const char *nombre) {
    if (dictionary_has_key(lista_mutexes, (char *)nombre)) return; //ya existe, y hago el casteo por el compilador por el warning 
    t_mutex *nuevo = malloc(sizeof(t_mutex));
    nuevo->nombre = strdup(nombre); //copio el string para no depender del original 
    nuevo->dueno_pid = -1; //le digo qie arranque sin dueÑo ññ
    nuevo->espera  = queue_create();
    dictionary_put(lista_mutexes, (char *)nombre, nuevo);
}

//enfocado en intentar tomar el mutex, devuelve true si lo tomo, false si se quedo esperando
bool mutex_lock(const char *nombre, t_proceso *proceso_solicitante) {
    t_mutex *mutex = dictionary_get(lista_mutexes, (char *)nombre);
    if (!mutex) return false; //por si el proceso no lo crea

    if (mutex->dueno_pid == -1) { //esta libre, lo tomamos al toque 
        mutex->dueno_pid = proceso_solicitante->pid;
        log_info(logger, "## (%u) Toma el Mutex %s", proceso_solicitante->pid, nombre);
        return true;}
        
    queue_push(mutex->espera, proceso_solicitante);
    return false; 
}
//liberamos el mutex si habia alguien esperando
t_proceso *mutex_unlock(const char *nombre, uint32_t pid_que_libera) {
    t_mutex *mutex = dictionary_get(lista_mutexes, (char *)nombre);

    if (!mutex || mutex->dueno_pid != pid_que_libera) return NULL; //validacion, ya q el que libera tiene que ser el dueño actual
    log_info(logger, "## (%u) Libera el Mutex %s", pid_que_libera, nombre);

    if (queue_is_empty(mutex->espera)) { //no habia nadie esperando 
        mutex->dueno_pid = -1; //queda libre
        return NULL; }

        //habia alguien esperando, le pasamos el mutex al primero de la cola (fifo sin herencia de prioridad)
    t_proceso *siguiente = queue_pop(mutex->espera);
    mutex->dueno_pid = siguiente->pid;
    log_info(logger, "## (%u) Toma el Mutex %s", siguiente->pid, nombre);
    return siguiente;   
}