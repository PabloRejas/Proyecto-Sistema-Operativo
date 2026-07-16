#include "ks_colas.h"

static void destruir_io_info(void *p);
// lucas: inicializamos porque me llenaba de datos basura al no llamar todavia list_create()
t_list *cola_new = NULL;
t_list *cola_ready = NULL;
t_list *cola_blocked = NULL;

t_dictionary *procesos_en_exec = NULL;

pthread_mutex_t mutex_cola_new;
pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_blocked;
pthread_mutex_t mutex_exec;

t_list *cpus_conectadas = NULL; // t_cpu_info
pthread_mutex_t mutex_cpus_conectadas;

t_list *ios_conectadas = NULL;
pthread_mutex_t mutex_ios_conectadas;

t_list *cola_susp_blocked = NULL;
pthread_mutex_t mutex_susp_blocked = PTHREAD_MUTEX_INITIALIZER;

t_list *cola_susp_ready = NULL;
pthread_mutex_t mutex_susp_ready = PTHREAD_MUTEX_INITIALIZER;

pthread_mutex_t mutex_colas_cmn = PTHREAD_MUTEX_INITIALIZER;


void inicializar_colas(void){
    cola_new = list_create();
    cola_ready = list_create();
    cola_blocked = list_create();
    procesos_en_exec = dictionary_create();
    cpus_conectadas = list_create();
    ios_conectadas = list_create();
    cola_susp_blocked = list_create();
    cola_susp_ready = list_create();

    pthread_mutex_init(&mutex_ios_conectadas, NULL);
    pthread_mutex_init(&mutex_cola_new, NULL);
    pthread_mutex_init(&mutex_cola_ready, NULL);
    pthread_mutex_init(&mutex_cola_blocked, NULL);
    pthread_mutex_init(&mutex_exec, NULL);
    pthread_mutex_init(&mutex_cpus_conectadas, NULL);

    if(strcmp(planificador_algoritmo, "CMN") == 0){
        inicializar_colas_cmn(config);
    }
}
// lucas: la logica que uso es darle acceso a un hilo, que haga lo te deba de hacer, y despues sacarle el permiso para que otro hilo tenga acceso
void agregar_a_new(t_proceso *proceso){
    pthread_mutex_lock(&mutex_cola_new); // lucas: solo un hilo accede a la cola
    list_add(cola_new, proceso);
    pthread_mutex_unlock(&mutex_cola_new); // lucas: libero para que otro hilo lo pueda usar
}

void agregar_a_ready(t_proceso *proceso){
    proceso->estado = ESTADO_READY; // lucas: mutex solo va a proteger la cola, no el proceso
    if(strcmp(planificador_algoritmo, "CMN") == 0){ //lucas(27/5): si es CMN encolar en la cola q corresponda segun la prioridad
        agregar_a_ready_cmn(proceso);
    } else {
    pthread_mutex_lock(&mutex_cola_ready);
    list_add(cola_ready, proceso);
    pthread_mutex_unlock(&mutex_cola_ready);
    }
}

void agregar_a_blocked(t_proceso *proceso){
    proceso->estado = ESTADO_BLOCKED;
    pthread_mutex_lock(&mutex_cola_blocked);
    list_add(cola_blocked, proceso);
    pthread_mutex_unlock(&mutex_cola_blocked);
    sem_post(&proceso->sem_en_blocked); // señalizar que ya está en blocked
}

t_proceso *sacar_de_ready(void){
    pthread_mutex_lock(&mutex_cola_ready);
    t_proceso *p = list_is_empty(cola_ready) ? NULL : list_remove(cola_ready, 0);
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

t_proceso *buscar_en_blocked_por_pid(uint32_t pid) {
    pthread_mutex_lock(&mutex_cola_blocked);
    t_proceso *resultado = NULL;
    for (int i = 0; i < list_size(cola_blocked); i++) {
        t_proceso *p = list_get(cola_blocked, i);
        if (p->pid == pid) {
            resultado = p;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cola_blocked);
    return resultado;
}
t_list *cola_pendientes_creacion_km = NULL;
pthread_mutex_t mutex_pendientes_creacion_km = PTHREAD_MUTEX_INITIALIZER;

//Añade el proceso a la cola de pendientes de creacion a KM
void agregar_a_pendientes_creacion_km(t_proceso *proceso) {
    pthread_mutex_lock(&mutex_pendientes_creacion_km);
    if (cola_pendientes_creacion_km == NULL) cola_pendientes_creacion_km = list_create();
    list_add(cola_pendientes_creacion_km, proceso);
    pthread_mutex_unlock(&mutex_pendientes_creacion_km);
}

//Busca un proceso por PID en la cola de pendientes de creacion a KM, lo saca y lo devuelve
t_proceso *sacar_de_pendientes_creacion_km_por_pid(uint32_t pid) {
    pthread_mutex_lock(&mutex_pendientes_creacion_km);
    t_proceso *resultado = NULL;
    if (cola_pendientes_creacion_km != NULL) {
        for (int i = 0; i < list_size(cola_pendientes_creacion_km); i++) {
            t_proceso *p = list_get(cola_pendientes_creacion_km, i);
            if (p->pid == pid) {
                resultado = list_remove(cola_pendientes_creacion_km, i);
                break;
            }
        }
    }
    pthread_mutex_unlock(&mutex_pendientes_creacion_km);
    return resultado;
}
/*lucas(8/5): la llama atender_cliente cuando una CPU manda HANDSHAKE_CPU, desde aca el planificador la "ve"
sin esto la CPU se conecta pero el KS ni se entera de que existe xd*/
void registrar_cpu(int id_cpu, int socket_datos){
    pthread_mutex_lock(&mutex_cpus_conectadas); //lucas(8/5): tomamos el locl antes de tocar la lista, sino es race condition feo
    t_cpu_info *info = malloc(sizeof(t_cpu_info));
    if(info == NULL){ //por las dudas, si malloc falla no explotamos xd
        log_error(logger, "registrar_cpu: malloc fallo");
        pthread_mutex_unlock(&mutex_cpus_conectadas);
        return;
    }
    info->id_cpu = id_cpu;
    info->socket_datos = socket_datos;
    info->socket_interrupcion = -1; // BUG: un proceso puede recibir FIN_QUANTUM antes de que esté listo el socket_interrupcion (si no me equivoco)
                                    // Tal vez se podría solucionar esperando a que CPU le avise a KS que empezó a ejecutar el proceso que recibió (una confirmación de que se recibió el proceso)
    info->esperando_memoria = false;
    list_add(cpus_conectadas, info);//guardamos el pntero
    pthread_mutex_unlock(&mutex_cpus_conectadas);
}

/*lucas(8/5): buscamos una cpu por su id, la usamos cuando tebemos el id_cpu pero necesitamos el socket o el struct entero
por ejm: cuando llega un FIN_QUANTUM y queremos avisarke a esa CPU especifica*/
t_cpu_info *cpu_info_por_id(int id_cpu){
    pthread_mutex_lock(&mutex_cpus_conectadas);
    t_cpu_info *resultado = NULL;
    for(int i = 0; i < list_size(cpus_conectadas); i++){ //creo que se puede mejorar xd
        t_cpu_info *info = list_get(cpus_conectadas, i);
        if(info->id_cpu == id_cpu){resultado = info; break;} //lucas(8/5): la encontramos, cortamos la busqueda
    }
    pthread_mutex_unlock(&mutex_cpus_conectadas);
    return resultado;
}


bool cpu_esta_libre(int id_cpu){
    /*lucas(8/5): string_itoa es una commons, agarra un int y devuelve un char* mallocado (si es que se dice asi)
    la usamos porque procesos_en_exec es una t_dictionary y commons solo acepta strings como key */
    char *clave = string_itoa(id_cpu);
    pthread_mutex_lock(&mutex_exec);   
    bool libre = !dictionary_has_key(procesos_en_exec, clave); //lucas: si no esta en exec, entocnes esta libre
    pthread_mutex_unlock(&mutex_exec);
    free(clave);  //lucas(8/5): ojoo string_itoa hace malloc, hay que liberar sino leak xd                   
    return libre;
}

void destruir_colas(void){
    list_destroy_and_destroy_elements(cola_new, (void *)destruir_proceso); //lucas: ya que list_destroy no liberaba los elementos de la lista
    list_destroy_and_destroy_elements(cola_ready, (void *)destruir_proceso);
    list_destroy_and_destroy_elements(cola_blocked, (void *)destruir_proceso);
    dictionary_destroy_and_destroy_elements(procesos_en_exec, (void *)destruir_proceso);
    //lucas(26/5): tambien hay q liberar cpus_conectadas e ios_conectadas, sino leak xd
    list_destroy_and_destroy_elements(cpus_conectadas, free);   //t_cpu_info no tiene punteros adentro, alcanza con free
    list_destroy_and_destroy_elements(ios_conectadas, destruir_io_info);
    pthread_mutex_destroy(&mutex_cola_new);
    pthread_mutex_destroy(&mutex_cola_ready);
    pthread_mutex_destroy(&mutex_cola_blocked);
    pthread_mutex_destroy(&mutex_exec);
    pthread_mutex_destroy(&mutex_cpus_conectadas);   //lucas(26/5): faltaba destruir estos 2 mutex tambien, me tiraba warning
    pthread_mutex_destroy(&mutex_ios_conectadas);
}

//~~~~~~~~~~~~~~~~~~~~(26/5)~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//lucas(25/5): libera el strdup del nombre + el struct (lo usa list_destroy_and_destroy_elements)
static void destruir_io_info(void *p){
    t_io_info *io = p;
    free(io->nombre);
    free(io);
}

//lucas(26/5): igual q registrar_cpu pero para los IOs, la llama atender_cliente cuando llega un HANDSHAKE_IO
//lo que pasaba era que despachar_io_a_dispositivo no sabia a q socket mandar la peticion
void registrar_io(char *nombre, int socket_datos){
    pthread_mutex_lock(&mutex_ios_conectadas);
    t_io_info *info = malloc(sizeof(t_io_info));
    if(info == NULL){
        log_error(logger, "registrar_io: malloc fallo");
        pthread_mutex_unlock(&mutex_ios_conectadas);
        return;
    }
    info->nombre = strdup(nombre);  //lucas(26/5): hago una copia porq el q me llama hace free del original despues
    info->socket_datos = socket_datos;
    list_add(ios_conectadas, info);
    pthread_mutex_unlock(&mutex_ios_conectadas);
}

t_proceso *proceso_en_exec(int id_cpu){
    char *clave_cpu = string_itoa(id_cpu);
    pthread_mutex_lock(&mutex_exec);
    t_proceso *proceso = dictionary_get(procesos_en_exec, clave_cpu);
    pthread_mutex_unlock(&mutex_exec);
    free(clave_cpu);
    return proceso;
}

t_proceso *sacar_de_blocked_por_pid(uint32_t pid){
    pthread_mutex_lock(&mutex_cola_blocked);
    t_proceso *encontrado = NULL;
    for(int i = 0; i < list_size(cola_blocked); i++){ //lucas(26/5): creo q se puede mejorar pero por ahora va bien
        t_proceso *proceso = list_get(cola_blocked, i);
        if(proceso->pid == pid){
            encontrado = list_remove(cola_blocked, i); //lo encontramos, lo sacamos
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cola_blocked);
    return encontrado;
}

//~~~~~~~~~~~~~~~~~~ CMN colas por prioridad (seccion para ir probando en si para lo que es CMN) +~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

t_list *colas_ready_cmn = NULL;
char **algoritmos_por_cola = NULL;
uint32_t cantidad_colas_cmn = 0;

void inicializar_colas_cmn(t_config *config){
    algoritmos_por_cola = config_get_array_value(config, "QUEUES_ALGORITHMS");
    cantidad_colas_cmn = string_array_size(algoritmos_por_cola);
    //lucas(27/5): creo N listas vacias, una por nivel de priopridad
    colas_ready_cmn = list_create();
    for(uint32_t i = 0; i < cantidad_colas_cmn; i++){
        list_add(colas_ready_cmn, list_create());
    }
    log_debug(logger, "CMN inicializado con %u colas", cantidad_colas_cmn);
}

void agregar_a_ready_cmn(t_proceso *proceso){
    /*lucas(27/5): la prioridad del proceso viene del INIT_PROC, si esta fuera de rango, el TP
    dice q no se planifica (cita literal): "no se deberan planificar Procesos que tengan un nivel de prioridad
    fuera del rango definido dentro del archivo de configuracion"  */
    pthread_mutex_lock(&mutex_colas_cmn);
    if(proceso->prioridad >= cantidad_colas_cmn){
        log_warning(logger, "PID %u tiene prioridad %u fiera de rango (max %u) -- no se planifica",
            proceso->pid, proceso->prioridad, cantidad_colas_cmn - 1);
            pthread_mutex_unlock(&mutex_colas_cmn);
            return;
    }
    //lucas(27/5): lo meto al final de la cola q corresponde, FIFO/RR igual recorren con list_remove(0)
    t_list *cola = list_get(colas_ready_cmn, proceso->prioridad);
    list_add(cola, proceso);
    pthread_mutex_unlock(&mutex_colas_cmn);
}

//lucas(27/5): prioridad 0 = la MAS prioritariam, por lo que recorro de 0 a N-1 y devuelvo
//el primero q encuentre en una cola q no este vacia
t_proceso *sacar_de_cmn(void){
    pthread_mutex_lock(&mutex_colas_cmn);
    for(uint32_t i = 0; i < cantidad_colas_cmn; i++){
        t_list *cola = list_get(colas_ready_cmn, i);
        if(!list_is_empty(cola)){
            t_proceso *proceso = list_remove(cola, 0);
            pthread_mutex_unlock(&mutex_colas_cmn);
            return proceso;
        }
    }
    pthread_mutex_unlock(&mutex_colas_cmn);
    return NULL; //ninguna cola tiene procesos, no hay nada para sacar xd
}

//~~~~~~~~~~ herencia de prioridad (4/6) ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//lucas(4/6): busca el proceso por PID. Lo necesito en mutex_lock/unlock para
//modificar la prioridad del dueño del mutex, recorre todas las colas xd


/* Para usar con list_find, devuelve true si el proceso coincide con el pid buscado pero con la implementacion actual ya no es necesaria porque se usaban funciones anidadas y tiraba errores
static bool coincide_con_pid(void *elemento) {
    t_proceso *proceso_actual = elemento;
    return proceso_actual->pid == pid_buscado;
}*/

t_proceso *buscar_proceso_por_pid(uint32_t pid) {
    t_proceso *resultado = NULL;

    // Buscar en NEW
    pthread_mutex_lock(&mutex_cola_new);
    for (int i = 0; i < list_size(cola_new); i++) {
        t_proceso *proceso = list_get(cola_new, i);
        if (proceso->pid == pid) { resultado = proceso; break; }
    }
    pthread_mutex_unlock(&mutex_cola_new);
    if (resultado) return resultado;

    // Buscar en READY (CMN o FIFO/RR)
    if (strcmp(planificador_algoritmo, "CMN") == 0) {
        pthread_mutex_lock(&mutex_colas_cmn);
        for (uint32_t i = 0; i < cantidad_colas_cmn && !resultado; i++) {
            t_list *cola = list_get(colas_ready_cmn, i);
            for (int j = 0; j < list_size(cola) && !resultado; j++) {
                t_proceso *proceso = list_get(cola, j);
                if (proceso->pid == pid) resultado = proceso;
            }
        }
        pthread_mutex_unlock(&mutex_colas_cmn);
    } else {
        pthread_mutex_lock(&mutex_cola_ready);
        for (int i = 0; i < list_size(cola_ready); i++) {
            t_proceso *proceso = list_get(cola_ready, i);
            if (proceso->pid == pid) { resultado = proceso; break; }
        }
        pthread_mutex_unlock(&mutex_cola_ready);
    }
    if (resultado) return resultado;

    // Buscar en BLOCKED
    pthread_mutex_lock(&mutex_cola_blocked);
    for (int i = 0; i < list_size(cola_blocked); i++) {
        t_proceso *proceso = list_get(cola_blocked, i);
        if (proceso->pid == pid) { resultado = proceso; break; }
    }
    pthread_mutex_unlock(&mutex_cola_blocked);
    if (resultado) return resultado;

    // Buscar en EXEC
    pthread_mutex_lock(&mutex_exec);
    t_list *claves = dictionary_keys(procesos_en_exec);
    for (int i = 0; i < list_size(claves); i++) {
        char *clave = list_get(claves, i);
        t_proceso *p = dictionary_get(procesos_en_exec, clave);
        if (p && p->pid == pid) { resultado = p; break; }
    }
    list_destroy(claves);
    pthread_mutex_unlock(&mutex_exec);

    return resultado;
}
//lucas(4/6): cuando el dueño hereda nueva prio en CMN, hay q sacarlo de la cola
//de su prio vieja y meterlo en la cola de su prio nueva (sino se queda en la incorrecta)
void mover_proceso_de_cola_cmn(t_proceso *proceso, uint32_t prioridad_anterior){
    //solo aplica si estamos en CMN, sino no hay multiples colas xd
    if(strcmp(planificador_algoritmo, "CMN") != 0) return;

    if(prioridad_anterior >= cantidad_colas_cmn) return;
    
    pthread_mutex_lock(&mutex_colas_cmn);
    //saco el proceso de la cola de su prio vieja (puede no estar si esta en EXEC)
    t_list *cola_de_prioridad_vieja = list_get(colas_ready_cmn, prioridad_anterior);
    for (int i = 0; i < list_size(cola_de_prioridad_vieja); i++) {
        t_proceso *p = list_get(cola_de_prioridad_vieja, i);
        if (p->pid == proceso->pid) {
            list_remove(cola_de_prioridad_vieja, i);
            break;
        }
    }
    //lo meto en la cola de su prio nueva (al final, FIFO)
    pthread_mutex_unlock(&mutex_colas_cmn);
    agregar_a_ready_cmn(proceso);
}

//lucas(6/6): la llama el timer de suspension cuando un proceso lleva mas de SUSPENSION_TIMEOUT en BLOCK
void agregar_a_susp_blocked(t_proceso *proceso) {
    pthread_mutex_lock(&mutex_susp_blocked);
    list_add(cola_susp_blocked, proceso);
    pthread_mutex_unlock(&mutex_susp_blocked);
}

//lucas(6/6): la llama el case ESPACIO_LIBRE cuando un proceso suspendido termina su IO
void agregar_a_susp_ready(t_proceso *proceso) {
    pthread_mutex_lock(&mutex_susp_ready);
    list_add(cola_susp_ready, proceso);
    pthread_mutex_unlock(&mutex_susp_ready);
}

//lucas(6/6): busca y saca el proceso de cola_susp_blocked. Lo uso en IO_FINALIZADA
//cuando el proceso q termino IO estaba suspendido
t_proceso *sacar_de_susp_blocked_por_pid(uint32_t pid) {
    pthread_mutex_lock(&mutex_susp_blocked);
    t_proceso *encontrado = NULL;
    for(int i = 0; i < list_size(cola_susp_blocked); i++){
        t_proceso *proceso = list_get(cola_susp_blocked, i);
        if(proceso->pid == pid){
            encontrado = list_remove(cola_susp_blocked, i);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_susp_blocked);
    return encontrado;
}

//lucas(6/6): saca el proceso de cola_susp_ready (lo uso cuando lo des-suspendo)
t_proceso *sacar_de_susp_ready_por_pid(uint32_t pid) {
    pthread_mutex_lock(&mutex_susp_ready);
    t_proceso *encontrado = NULL;
    for(int i = 0; i < list_size(cola_susp_ready); i++){
        t_proceso *proceso = list_get(cola_susp_ready, i);
        if(proceso->pid == pid){
            encontrado = list_remove(cola_susp_ready, i);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_susp_ready);
    return encontrado;
}
//~~~~~~~~~~~~~~~~~~~~~+
void registrar_socket_interrupciones(uint32_t id_cpu, int socket_interrupciones){
    pthread_mutex_lock(&mutex_cpus_conectadas);
    for(int indice = 0; indice < list_size(cpus_conectadas); indice ++){
        t_cpu_info *cpu_info = list_get(cpus_conectadas, indice);
        if(cpu_info->id_cpu == id_cpu){
            cpu_info->socket_interrupcion = socket_interrupciones;
            log_debug(logger, "CPU %u: socket de interrupciones registrado", id_cpu);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cpus_conectadas);
}

