#include "ks_mutex.h"
#include "ks_colas.h"
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>

typedef struct{
    char *nombre;
    int dueno_pid;  //PID del que lo tiene, o -1 si esta libre xd
    uint32_t prioridad_original_dueno;
    t_list *espera; 
} t_mutex;

//crea un mutex nuevo con ese nombre. si ya existe no hace nada *no hace nada*
void mutex_init(const char *nombre){
    if(dictionary_has_key(lista_mutexes, (char *)nombre)) return; //ya existe, y hago el casteo por el compilador por el warning 
    t_mutex *nuevo = malloc(sizeof(t_mutex));
    nuevo->nombre = strdup(nombre); //copio el string para no depender del original 
    nuevo->dueno_pid = -1; //le digo qie arranque sin dueÑo ññ
    nuevo->espera  = list_create();
    dictionary_put(lista_mutexes, (char *)nombre, nuevo);
}

//enfocado en intentar tomar el mutex, devuelve true si lo tomo, false si se quedo esperando
bool mutex_lock(const char *nombre, t_proceso *proceso_solicitante){
    t_mutex *mutex = dictionary_get(lista_mutexes, (char *)nombre);
    if(!mutex) return false; //por si el proceso no lo crea

    if(mutex->dueno_pid == -1){ //esta libre, lo tomamos al toque 
        mutex->dueno_pid = proceso_solicitante->pid;
        mutex->prioridad_original_dueno = proceso_solicitante->prioridad; //lucas(4/6): guardamos su prio original
        log_info(logger, "## (%u) Toma el Mutex %s", proceso_solicitante->pid, nombre);
        return true;}
        
    list_add(mutex->espera, proceso_solicitante);
    //lucas(4/6): numero MAS chico = prioridad MAS alta, por lo q si el proceso_solicitante tiene mas prio q el dueño,
    //el dueño tiene q heredar para terminaar rapido y liberar el mutex
    t_proceso *dueno = buscar_proceso_por_pid(mutex->dueno_pid);
    if(dueno != NULL && proceso_solicitante->prioridad < dueno->prioridad){
        uint32_t prioridad_anterior = dueno->prioridad;
        dueno->prioridad = proceso_solicitante->prioridad; //el dueño hereda temporalmente

        log_info(logger, "## %u Cambio de prioridad: %u - %u",
                dueno->pid, prioridad_anterior, dueno->prioridad);

        //lucas(4/6): ojo, si el dueño estaba en READY (CMN), ahora pertenece a OTRA cola (la de su nueva prio xd)
        // hay q sacarlo de la cola vieja y meterlo en la nueva, sino queda en la cola equivocada
        if(dueno->estado == ESTADO_READY) mover_proceso_de_cola_cmn(dueno, prioridad_anterior);
    }
    return false; //proceso_solicitante queda bloqueado, el case del switch lo manda a BLOCKED
}
//liberamos el mutex si habia alguien esperando
t_proceso *mutex_unlock(const char *nombre, uint32_t pid_que_libera){
    t_mutex *mutex = dictionary_get(lista_mutexes, (char *)nombre);
    if(!mutex || mutex->dueno_pid != pid_que_libera) return NULL; //validacion, ya q el que libera tiene que ser el dueño actual

    //---------lucas(4/6):restaurar prioridad original (si la habia heredado)-------------------------------
    t_proceso *dueno = buscar_proceso_por_pid(pid_que_libera);
    if(dueno != NULL && dueno->prioridad != mutex->prioridad_original_dueno){
        uint32_t anterior = dueno->prioridad;
        dueno->prioridad = mutex->prioridad_original_dueno;
        log_info(logger, "## %u Cambio de prioridad: %u - %u",
                dueno->pid, anterior, dueno->prioridad);

        if(dueno->estado == ESTADO_READY) mover_proceso_de_cola_cmn(dueno, anterior);
    }
    log_info(logger, "## (%u) Libera el Mutex %s", pid_que_libera, nombre);

    if(list_is_empty(mutex->espera)){ //no habia nadie esperando 
        mutex->dueno_pid = -1; //queda libre
        return NULL; }

    //lucas(15/6): asi va, si quedan esperando MAS prioritarios el nuevo dueño hereda
    t_proceso *siguiente = list_remove(mutex->espera, 0);
    mutex->dueno_pid = siguiente->pid;
    mutex->prioridad_original_dueno = siguiente->prioridad;
    log_info(logger, "## (%u) Toma el Mutex %s", siguiente->pid, nombre);

    //lucas(15/6): herencia en cadena, etonces si quedan esperando MAS prioritarios, el nuevo dueño hereda la prio del mas prioritario
    for(int i = 0; i < list_size(mutex->espera); i++){
        t_proceso *esperando = list_get(mutex->espera, i);
        if(esperando->prioridad < siguiente->prioridad){
            uint32_t anterior = siguiente->prioridad;
            siguiente->prioridad = esperando->prioridad;
            log_info(logger, "## %u Cambio de prioridad: %u - %u", siguiente->pid, anterior, siguiente->prioridad);
            if(siguiente->estado == ESTADO_READY) mover_proceso_de_cola_cmn(siguiente, anterior);
        }
    }
    return siguiente;  //lucas(4/6): atender_cliente lo va a sacar de BLOCKED y mandar a READY
}