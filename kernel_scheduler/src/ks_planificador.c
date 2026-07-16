

#include "ks_planificador.h"
#include "ks_colas.h"
#include "ks_conexiones.h"
#include <unistd.h>
#include <semaphore.h> 

sem_t sem_cpus_desalojadas;
static pthread_mutex_t mutex_lista_desalojados = PTHREAD_MUTEX_INITIALIZER;
static int cpus_a_esperar = 0;
bool flag_planificacion_pausada = false;
//lucas(27/5): lista temporal con los procesos deslojados, al final de la comptacion los reencolo
// al principio de READY segun el tp
static t_list *procesos_desalojados_compactacion = NULL;
static void solicitar_suspension_a_km(uint32_t pid);
// Marcos(8/7): Necesita ser variable global porque si se pasa como parámetro de
// finalizar_proceso_actual no se puede usar en list_iterate
static const char *motivo_finalizacion = NULL;

static void finalizar_proceso_actual(void *elemento){
    t_proceso *proceso_actual = elemento;
    cambiar_estado_proceso(proceso_actual, ESTADO_EXIT);
    log_info(logger,
             "## (%u) finalizó su ejecución con motivo de %s",
             proceso_actual->pid,
             motivo_finalizacion);
}

// Marcos(8/7): Da miedo esta función, es un TODO???
static void finalizar_proceso_del_dict(char *clave, void *elemento){
    (void) clave;
    finalizar_proceso_actual(elemento);
}

void cambiar_estado_proceso(t_proceso *proceso, estado_proceso nuevo_estado) {
    if(proceso == NULL) return; //para evitar que se rompa con null
    estado_proceso estado_anterior = proceso->estado;//primeroo guardamos antes de pisarlo para el log xd
    proceso->estado = nuevo_estado; 
    log_info(logger, "## (%u) Pasa del estado %s al estado %s",
             proceso->pid,
             estado_a_string(estado_anterior),
             estado_a_string(nuevo_estado));
}
// ~~~~~~~~~~~~~~~~~~~~~~~~ HILO DEL PLANIFICADPR ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

//un hilo aparte que se va a dedicar moverse entre colas
static void *bucle_planificador(void *arg){ //no creo que lo usemos en otro lado
    (void)arg; //pthread_create me exigia void*(*)(void*), pero no usamos arg xd, igual creo que se ouede mejorar
    while(1){
        planificar_largo_plazo();
        planificar_corto_plazo();
        usleep(50000); //50ms para que no se coma la CPU al pedo, igual en el tp no se emnciona ningun valor 
    }
    return NULL;
}
//la llama el main una sola vez para arrancar el planificador aparte, en otro hilo
void iniciar_hilo_planificador(void){
    pthread_t hilo_planificador;
    pthread_create(&hilo_planificador, NULL, bucle_planificador, NULL);
    pthread_detach(hilo_planificador);  //le decimos al sistema que se libere solo cuando termine, no vamos a hacer join (igual el while(1) nunca termina xd)
    log_debug(logger, "Hilo planificador iniciado"); //para el debugging nomas
}

// ~~~~~~~~~~~~~~~~~~~~~~~~ P. LARHO PLAZO ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~+~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void planificar_largo_plazo(void){
    t_proceso *proceso = sacar_de_new(); //hay alguien esperando a ser atendido?????
    if(!proceso) return;  // nop, entonces salimos
    cambiar_estado_proceso(proceso, ESTADO_READY); 
    agregar_a_ready(proceso);  
    evaluar_desalojo_por_prioridad(proceso); //lucas(4/6): solo si QUEUE_PREEMPTION=TRUE
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~ P. CORTO PLAZO ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

//decide que proceso ejecutar segun el algorimo
//lucas(27/5): antes en el checkp2 lo deje para que haga solo FIFO+RR
//ahora con el checkpoint 3 si el algoritmo es CMN, usamos sacar_de_cmn en lugar del sacar_de_ready
t_proceso *elegir_siguiente_de_ready(void) {
    if(strcmp(planificador_algoritmo, "FIFO") == 0 || strcmp(planificador_algoritmo, "RR") == 0){
        return sacar_de_ready();  
    }
    if(strcmp(planificador_algoritmo, "CMN") == 0){
        return sacar_de_cmn();
    }
    log_warning(logger, "Algoritmo desconocido_ %s", planificador_algoritmo);
    return NULL; 
}

//lucas(8/5): recorre TODAS las CPUs conectadas, asu tenemos multi-CPU sin nada raro xd
void planificar_corto_plazo(void) {
    if(flag_planificacion_pausada) return; //lucas(27/5): la idea es que si estamos en plena compactacion, no dispatchear procesos a las CPUs (las tablas de segmentos las estaran moviendo KM)
    if(!cpus_conectadas || list_is_empty(cpus_conectadas)) return; //si no hay CPUs no hay nada que hacer, ni modo

    for(int i = 0; i < list_size(cpus_conectadas); i++){ //lucas(8/5): iteramos cada CPU conectada y vemos si alguna esya libre
        t_cpu_info *cpu = list_get(cpus_conectadas, i);

        if (cpu->esperando_memoria) {
            continue;
        }

        //convertimos el cpu_id a string porque el dictionary de commons usa strings como key
        char *clave_cpu = string_itoa(cpu->id_cpu);

 //lucas(8/5): esta CPU tiene un proceso ejecutando???? Sisi --> la salteamos, no le vamos a pisar el laburo xd       
        if(dictionary_has_key(procesos_en_exec, clave_cpu)){
            free(clave_cpu); 
            continue;
        }
        free(clave_cpu); 
        t_proceso *proceso = elegir_siguiente_de_ready(); //lucas(8/5): cpu libre, buscamos el proximo proceso en READY
        if(!proceso) break; //pensar que si READY esta vacio ya no tiene sentido seguir mirando las otras CPUs

        asignar_proceso_a_cpu(cpu->id_cpu, proceso);
        iniciar_temporizador_quantum(cpu->id_cpu, proceso->pid, proceso->prioridad); //<----- lucas(25/5): aca esta la clave, si es RR arranca el timer, peeeero si es FIFO no hace nada

        Paquete paquete_envio_pid;
        crear_paquete(&paquete_envio_pid, DEVOLVER_PID);
        buffer_agregar_uint32(&paquete_envio_pid.payload, proceso->pid);
        enviar_paquete(cpu->socket_datos, &paquete_envio_pid);
        liberar_paquete(&paquete_envio_pid);
    } 
}

void asignar_proceso_a_cpu(int cpu_id, t_proceso *proceso){
    cambiar_estado_proceso(proceso, ESTADO_EXEC); 
    char clave_cpu[16];
    snprintf(clave_cpu, 16, "%d", cpu_id); 
    asignar_a_exec(clave_cpu, proceso); 
}
//~~~~~~~~~~~~~~~~~~~~~ TIMER DE QUANTIM RR ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//lucas(25/5):struct chiquito q viaja al hilo del timer
typedef struct{
    uint32_t id_cpu; //a que cpu le toca
    uint32_t pid; //que proceso estaba corriendo cuando se armo el timer
} t_temporizador_quantum;

static void *bucle_temporizador_quantum(void *arg){
    t_temporizador_quantum *temporizador = arg;

    usleep(quantum_rr * 1000); //lucas(25/5): esta en ms y usleep pide microsegundos, por eso *1000
    char *clave_cpu = string_itoa(temporizador->id_cpu);

    pthread_mutex_lock(&mutex_exec);
    t_proceso *proceso_actual = dictionary_get(procesos_en_exec, clave_cpu);
    bool sigue_el_mismo = (proceso_actual != NULL && proceso_actual->pid == temporizador->pid);
    pthread_mutex_unlock(&mutex_exec);
    free(clave_cpu); //lucas(25/5): ojoo string_itoa hace malloc, sino leak

    if(sigue_el_mismo){
        //lucas(25/5): el proceso sigue ejecutando --> mando FIN_QUANTUM a la cpu para q lo desaloje
        Paquete paquete_fin;
        crear_paquete(&paquete_fin, FIN_QUANTUM);
        buffer_agregar_uint32(&paquete_fin.payload, temporizador->pid);

        t_cpu_info *cpu = cpu_info_por_id(temporizador->id_cpu);

        if(cpu == NULL){
            liberar_paquete(&paquete_fin);
            free(temporizador);
            return NULL;
        }

        if(cpu->socket_interrupcion != -1){
            enviar_paquete(cpu->socket_interrupcion, &paquete_fin);
        }

        liberar_paquete(&paquete_fin);

        log_info(logger, "## (%u) - Desalojado por fin de quantum", temporizador->pid);
    }
    free(temporizador); //el free aca porq nadie mas tiene el puntero a este struct (es solo nuestro)
    return NULL;
}

//lucas(15/6):decide si ESTA cola usa quantum, osea RR global siempre, CMN depende del
//algoritmo de la cola de la prioridad (QUEUES_ALGORITHMS), FIFO nunca obvio
static bool cola_usa_rr(uint32_t prioridad){
    if(strcmp(planificador_algoritmo, "RR") == 0) return true;
    if(strcmp(planificador_algoritmo, "CMN") == 0){
        if(prioridad >= cantidad_colas_cmn) return false;//prioridad fuera de rango
        return strcmp(algoritmos_por_cola[prioridad], "RR") == 0;
    }
    return false;//FIFO xd
}
//lucas(25/5): la llama planificador_corto_plazo cuando hace READY -->EXEC solo arranca si es RR
//(en FIFO no hay Q, asi q hacemos return temprano y listo)
void iniciar_temporizador_quantum(uint32_t id_cpu, uint32_t pid, uint32_t prioridad){
    if(!cola_usa_rr(prioridad)) return; //lucas(15/6(FIFO (o cola FIFO en CMN) no tiene quantum

    t_temporizador_quantum *temporizador = malloc(sizeof(t_temporizador_quantum));
    if(temporizador == NULL){
        log_error(logger, "iniciar_temporizador_quantum: malloc fallo");
        return;
    }
    temporizador->id_cpu = id_cpu;
    temporizador->pid = pid;

    pthread_t hilo;
    pthread_create(&hilo, NULL, bucle_temporizador_quantum, temporizador);
    pthread_detach(hilo); //se libera solo al terminar (igual q el bucle_planificador)
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~ PEDIDO COMPACTACION + COORDINACION DEL DESALOJO ~~~~~~~~~~~~~~~~~~~~
//lucas(27/5): la llama ks_inicializar.c una vez al arrancar el KS, asi el semaforo arranca en 0
void inicializar_compactacion(void){
    sem_init(&sem_cpus_desalojadas, 0, 0);   //arranca en 0 , el primer sem_wait se bloquea hasta el primer sem_post
}

void desalojar_todas_las_cpus(void){
    procesos_desalojados_compactacion = list_create();
    cpus_a_esperar = 0;

    //lucas(27/5): por cada CPU ocupada, mandar interrupcion y contar cuantas tenemos q esperar
    pthread_mutex_lock(&mutex_cpus_conectadas);
    for(int i = 0; i < list_size(cpus_conectadas); i++){
        t_cpu_info *cpu = list_get(cpus_conectadas, i);
        if(cpu_esta_libre(cpu->id_cpu)) continue; //pero sin proceso, no hace falta desalojar
        //cpus_a_esperar++;
        Paquete paquete;
        crear_paquete(&paquete, FIN_QUANTUM);
        if(cpu->socket_interrupcion != -1){
            t_proceso *p = proceso_en_exec(cpu->id_cpu);
            if(p != NULL) buffer_agregar_uint32(&paquete.payload, p->pid);
            cpus_a_esperar++; //lucas(13/6): solo cuento la q REALMENTE desalojo
            enviar_paquete(cpu->socket_interrupcion, &paquete);
        }
        liberar_paquete(&paquete);
    }
    pthread_mutex_unlock(&mutex_cpus_conectadas);
}
//lucas(27/5): espero N posts (uno por cada CPU desalojada)
void esperar_que_se_desalojen_todas(void){
    for(int i = 0; i < cpus_a_esperar; i++){
        sem_wait(&sem_cpus_desalojadas);
    }
}

//lucas(27/5): la llama el case FIN_QUANTUM en ks_conexiones.c cuando flag_planificacion_pausada da true
// osea la CPU vuelve durante una compactacion en curso
void registrar_cpu_desalojada(t_proceso *proceso){
    pthread_mutex_lock(&mutex_lista_desalojados);
    list_add(procesos_desalojados_compactacion, proceso);
    pthread_mutex_unlock(&mutex_lista_desalojados);

    sem_post(&sem_cpus_desalojadas); //un post por cada CPU q se desalojo xd
}

void encolar_al_principio_ready(t_proceso *proceso){
    proceso->estado = ESTADO_READY;
    if(strcmp(planificador_algoritmo, "CMN") == 0){
        //en CMN, principio de la cola de SU prioridad (no la global)
        pthread_mutex_lock(&mutex_colas_cmn);
        t_list *cola = list_get(colas_ready_cmn, proceso->prioridad);
        list_add_in_index(cola, 0, proceso);   //commons xd, mete en posicion 0
        pthread_mutex_unlock(&mutex_colas_cmn);
    } else {
        pthread_mutex_lock(&mutex_cola_ready);
        list_add_in_index(cola_ready, 0, proceso);
        pthread_mutex_unlock(&mutex_cola_ready);
    }
}

void replanificar_procesos_desalojados(void){
    if(!procesos_desalojados_compactacion) return;
    //encolar al PRINCIPIO de READY (lo dice el TP, son procesos q no tuvieron la culpa xd)
    while(!list_is_empty(procesos_desalojados_compactacion)){
        t_proceso *proceso = list_remove(procesos_desalojados_compactacion, 0);
        cambiar_estado_proceso(proceso, ESTADO_READY);
        encolar_al_principio_ready(proceso);
    }
    list_destroy(procesos_desalojados_compactacion);
    procesos_desalojados_compactacion = NULL;
}

/*lucas(4/6): la idea es q cuando entra un proceso nuevo a READY (sea por latgo o porq
vuelve de IO/MUTEX), miramos las CPUs ocupadas y si alguna tiene un proceso de prioridad
menor q el q llego, lo desalojamos para q entre el mas prioritario

solo desaloja UNA cpu por llamada, sino podria desalojar todas y queda feo xd */
void evaluar_desalojo_por_prioridad(t_proceso *recien_llegado){
    //si el config dice QUEUE_PREEMPTION=FALSE, no hago nada
    if(!desalojo_entre_colas) return;
    if(flag_planificacion_pausada) return;
    //lucas(4/6): si NO es CMN, no tiene sentido evaluar prioridades xd
    if(strcmp(planificador_algoritmo, "CMN") != 0) return;

    pthread_mutex_lock(&mutex_cpus_conectadas); //lucas(4/6): misma logica q en planificar_corto_plazo
    for(int i = 0; i < list_size(cpus_conectadas); i++){
        t_cpu_info *cpu = list_get(cpus_conectadas, i);
        char *clave = string_itoa(cpu->id_cpu); //commons, dictionary necesita string como key

        pthread_mutex_lock(&mutex_exec); 
        t_proceso *en_exec = dictionary_get(procesos_en_exec, clave);
        pthread_mutex_unlock(&mutex_exec);
        free(clave); //ojoo string_itoa hace malloc, hay q liberar sino leak

        //ojo: numero MAS chico = prioridad MAS alta, solo desalojo si recien_llegado.prio < en_exec.prio
        if(en_exec != NULL && en_exec->prioridad > recien_llegado->prioridad){

            Paquete pq;
            crear_paquete(&pq, FIN_QUANTUM);
            buffer_agregar_uint32(&pq.payload, en_exec->pid);
            if(cpu->socket_interrupcion != -1)
                enviar_paquete(cpu->socket_interrupcion, &pq); //lucas(13/6): el FIN_QUANTUM va por el socket de interrupciones
            liberar_paquete(&pq);

            log_info(logger, "## (%u) Prioridad: %u - Desalojado por cola más prioritaria por el proceso %u con prioridad %u",
                    en_exec->pid, en_exec->prioridad, recien_llegado->pid, recien_llegado->prioridad);

                    break; //lucas(4/6): solo desalojo UNA cpu por proceso recien llegado (TP no aclara cuantas, decido asi)
        }
    }
    pthread_mutex_unlock(&mutex_cpus_conectadas);
}
//~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
/*LUCAS(6/6): funcion q recorre TODAS las colas del KS y finaliza cada proceso q encuentre
La idea es q sea generica con el motivo, asi tambien la podemos usar despues para otros casos
(ej: SYSCALL_EXIT podria llamar a una version indivisual, o cierre del sistema), por ahora la uso solo BSOD */
void finalizar_todos_los_procesos_con(const char *motivo){

    motivo_finalizacion = motivo;
    
    //lucas(6/6): cola NEW, los q estaban esperando ser planificados
    pthread_mutex_lock(&mutex_cola_new);
    list_iterate(cola_new, finalizar_proceso_actual); //commons, similar al list_destroy_and_destroy_elements 
    pthread_mutex_unlock(&mutex_cola_new);

    //lucas(6/6): cola READY ----------------------------------------- ----------------------------------------
    //si el algoritmo es CMN tengo N colas, sino tengo 1 sola (FIFO/RR)
    if(strcmp(planificador_algoritmo, "CMN") == 0){
        for(uint32_t i = 0; i < cantidad_colas_cmn; i++){
            t_list *cola_de_prioridad = list_get(colas_ready_cmn, i);
            list_iterate(cola_de_prioridad, finalizar_proceso_actual);
        }
    }else{
        pthread_mutex_lock(&mutex_cola_ready);
        list_iterate(cola_ready, finalizar_proceso_actual);
        pthread_mutex_unlock(&mutex_cola_ready);
    }

    //lucas(6/6): cola NEW, los q estan esperando IO o MUTEX 
    pthread_mutex_lock(&mutex_cola_blocked);
    list_iterate(cola_blocked, finalizar_proceso_actual);
    pthread_mutex_unlock(&mutex_cola_blocked);

    //lucas(6/6): procesos en EXEC, estos viven en el dictionary procesos_en_exec (no en una lista)
    //hago un wrapper distinto porq dictionary_iterator pasa (clave, valor), distinto a list_iterate q pasa solo (valor)
    pthread_mutex_lock(&mutex_exec);
    dictionary_iterator(procesos_en_exec, finalizar_proceso_del_dict);
    pthread_mutex_unlock(&mutex_exec);
};

// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ TIMER DE SUSPENSION (BLOCK --> SUSP. BLOCK)~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
/*lucas(6/6): cita " por cada Proceso que entre al estado BLOCK, se deberá esperar un tiempo determinado por archivo de
 configuración. Si al transcurrir dicho tiempo el Proceso aún continúa en estado BLOCK, se lo deberá mover al estado SUSP. BLOCK" 
 aprovecho q el patron es EL MISMO q el timer quantum (bucle_temporizador_quantum) */
typedef struct{
    uint32_t pid;
} t_temporizador_suspension;

static void *bucle_timer_suspension(void *arg){
    t_temporizador_suspension *temporizador = arg;
    usleep(suspension_timeout * 1000); 
    //lucas(6/6):chequeo si el proceso TODAVIA esta en cola_blocked. si si --> suspender, si no --> fantasma xd  
    pthread_mutex_lock(&mutex_cola_blocked);
    //uso list_remove_by_condition de commons (mismo patron q en sacar_de_blocked_por_pid
    t_proceso *proceso = NULL;

    // Marcos(8/7): list_find? igual así funciona xd
    for(int i = 0; i < list_size(cola_blocked); i++){
        t_proceso *aux = list_get(cola_blocked, i);

        if(aux->pid == temporizador->pid){
            proceso = list_remove(cola_blocked, i);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cola_blocked);

    if(proceso != NULL){
        //lucas(6/6): sigue en BLOCK despues del timeout --> lo suspendo
        //le aviso a KM q mueva los segmentos del proceso a SWAP (eso lo hace Pablo/Uri)

        solicitar_suspension_a_km(proceso->pid);
        //cambio estado y lo meto en la cola de suspendidos
        cambiar_estado_proceso(proceso, ESTADO_SUSP_BLOCKED);  //emite el log "Pasa del estado..." :P
        proceso->momento_suspension = time(NULL);   //lucas(6/6): para ordenar despues en cola_susp_ready
                                                    //Marcos(8/7): dado que usamos FIFO, hace falta? (igual mejor que sobren checks a que falten xd)
        agregar_a_susp_blocked(proceso); 
    }
    free(temporizador);   
    return NULL;
}

//lucas(6/6): le mando al KM q mueva los segmentos del proceso a SWAP
static void solicitar_suspension_a_km(uint32_t pid){
    Paquete paquete;
    crear_paquete(&paquete, SUSPENDER_PROCESO);
    buffer_agregar_uint32(&paquete.payload, pid);
    enviar_a_kernel_memory(&paquete);
    liberar_paquete(&paquete);
}

//lucas(6/6): le pido al KM q restaure los segmentos del proceso desde SWAP a memoria
static void solicitar_desuspension_a_km(uint32_t pid){
    Paquete paquete;
    crear_paquete(&paquete, DESUSPENDER_PROCESO);
    buffer_agregar_uint32(&paquete.payload, pid);
    enviar_a_kernel_memory(&paquete);
    liberar_paquete(&paquete);
}

//lucas(6/6): la llama el switch del KS cuando un proceso entra a BLOCK
//desde el case SYSCALL_IO y el case SYSCALL_MUTEX_LOCK (cuando devuelve false)
void iniciar_temporizador_suspension(uint32_t pid){
    t_temporizador_suspension *temporizador = malloc(sizeof(t_temporizador_suspension));
    temporizador->pid = pid;
    pthread_t hilo;
    pthread_create(&hilo, NULL, bucle_timer_suspension, temporizador);
    pthread_detach(hilo);  
}

//lucas(6/6): cita TP: "se evaluará primero el q lleve mayor tiempo suspendido"
//numero MAS chico de prioridad = MAS prioritari
//numero MAS chico de momento_suspension = MAS tiempo suspenddo
static bool comparar_procesos_suspendidos(void *elemento_a, void *elemento_b){
    t_proceso *proceso_a = elemento_a;
    t_proceso *proceso_b = elemento_b;
    //lucas(6/6)primero comparo prioridad, el de menor prioridad va primero (mas prioritario)
    if(proceso_a->prioridad != proceso_b->prioridad)
        return proceso_a->prioridad < proceso_b->prioridad;

    //lucas(6/6):empate de prioridad: el q lleva MAS tiempo suspendido va primero
    //o sea el que tiene momento_suspension menor (se suspendio antes xd)
    return proceso_a->momento_suspension < proceso_b->momento_suspension;
}

/*lucas(6/6): la llama el case ESPACIO_LIBRE en ks_conexiones.c cuando KM avisa q se libero memoria
ordeno la cola_susp_ready por prioridad+antiguedad, recorro de mayor a menor prioridad y le pido a KM
q des-suspenda. Si KM dice OK, paso el proceso a READY. Si no, lo dejo en cola_susp_ready esperando otro ESPACIO_LIBRE
TP cita: "se recorrerán todos los Procesos suspendidos por orden de prioridad y se iran des-suspendiendo si
cuentan con espacio disponible para re-crear todos sus segmentos" */
void intentar_desuspender_procesos(void){
    pthread_mutex_lock(&mutex_susp_ready);

    //ordenar la cola usando list_sort de commons
    list_sort(cola_susp_ready, comparar_procesos_suspendidos);
    //lucas(6/6): recorrer y des-suspender cada uno, mando DESUSPENDER_PROCESO al KM en orden
    //El KM real deberia responder OK/ERROR ponele, pero todavia no esta 
    for(int i = 0; i < list_size(cola_susp_ready); i++){
        t_proceso *proceso = list_get(cola_susp_ready, i);
        solicitar_desuspension_a_km(proceso->pid);
        //lucas(6/6):por ahora confio en q el KM va a poder y lo paso a READY directo
        cambiar_estado_proceso(proceso, ESTADO_READY);
        proceso->momento_suspension = 0;//limpio
        agregar_a_ready(proceso);
    }
    //lucas(6/6):limpio la cola  todos los q estaban se fueron a READY
    list_clean(cola_susp_ready);
    pthread_mutex_unlock(&mutex_susp_ready);
}
//~~~~~~~~
//lucas(16/6): para no evitar repetir codigo la hago facil:
void continuar_proceso_en_cpu(int id_cpu, uint32_t pid){
    //lucas(16/6): el proceso hizo una syscall q NO bloquea (INIT_PROC, MUTEX_CREATE, etcc..),
    //sigue en EXEC, pero la CPU igual se desalojo y me pide el proximo pid
    //le devuelvo el MISMO pid para q siga ejecutando donde quedo asi de facil xd
    t_cpu_info *cpu = cpu_info_por_id(id_cpu);
    if(cpu == NULL) return;
    Paquete paquete_envio_pid;
    crear_paquete(&paquete_envio_pid, DEVOLVER_PID);
    buffer_agregar_uint32(&paquete_envio_pid.payload, pid);
    enviar_paquete(cpu->socket_datos, &paquete_envio_pid);
    liberar_paquete(&paquete_envio_pid);
}
