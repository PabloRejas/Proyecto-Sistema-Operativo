#include "km_base.h"
#include "km_conexiones.h"
#include <signal.h>
#include <errno.h>

t_dictionary* procesos;
t_list* memory_sticks;
t_list* t_hueco_de_memorias;
uint32_t memoria_total;
pthread_mutex_t mutex_procesos  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_memoria   = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_bitmap_swap = PTHREAD_MUTEX_INITIALIZER;

uint32_t tamanio_bloque;
uint32_t tamanio_swap_total;
t_bitarray* bitmap_swap = NULL;

// Variable global que controla el loop principal.
// volatile: el compilador no puede cachearla en un registro, la lee de memoria real en cada iteracion.
// sig_atomic_t: garantiza que la escritura/lectura es atomica a nivel hardware, seguro desde un signal handler.
static volatile sig_atomic_t km_ejecutando = 1;

// Prototipos
//static t_segmento* buscar_segmento(t_proceso* proceso, uint32_t id_segmento);

//   CREA UN PROCESO 
// dado un PID y un path, crea un proceso, lee las instrucciones del archivo y guarda el proceso en el diccionario de procesos
t_proceso* crear_proceso(uint32_t pid, char* path) {
    t_proceso* proceso = malloc(sizeof(t_proceso));
    proceso->pid = pid;
    proceso->path_instrucciones = string_duplicate(path); 
    proceso->instrucciones = list_create();

    //  Crear contexto (todo en 0) 
    proceso->contexto_de_ejecucion = calloc(1, sizeof(t_contexto_Proceso));
    proceso->contexto_de_ejecucion->tabla_segmentos = list_create();

    //  Abrir archivo 
    char *path_completo = string_from_format("%s/%s", path_base_scripts, path);
    FILE* file = fopen(path_completo, "r");

    if (file == NULL) {
        log_error(logger, "No se pudo abrir el archivo: %s", path_completo);
        free(path_completo);
        list_destroy(proceso->instrucciones);
        list_destroy(proceso->contexto_de_ejecucion->tabla_segmentos);
        free(proceso->contexto_de_ejecucion);                       
        free(proceso->path_instrucciones);
        free(proceso);
        return NULL;
    }
    free(path_completo);
    
    // Lee las líneas del archivo de pseudocodigo 
    char* linea = NULL; //getline si recibe el primer parametro como null, asigna memoria dinamicamente con malloc
    size_t len = 0; //si el segundo parametro es 0, getline asigna memoria y actualiza el valor con el tamaño asignado
    //en vez de usar getline se podia con fgets, pero el buffer debia asignarle un limite a leer por linea, abierto a sugerencias
    while (getline(&linea, &len, file) != -1)  {
        char* instruccion = string_duplicate(linea); //la instruccion leida se guarda en instruccion 
        string_trim_right(&instruccion); //remueve los espacios en blanco al final de la linea, incuyendo el \n que indica el fin de una instruccion
        list_add(proceso->instrucciones, instruccion); //se añade la instruccion en la lista de instrucciones del proceso 
    }
    //libero memoria 
    free(linea);
    fclose(file);

     // Guardar el pid en la key del diccionario de procesos, y el proceso como valor
    char* key = string_itoa(pid); // commons

    //protejo la escritura en el diccionario de procesos
    pthread_mutex_lock(&mutex_procesos);
    dictionary_put(procesos, key, proceso);
    pthread_mutex_unlock(&mutex_procesos);
    free(key);
    // Loggear la creacion del proceso y la cantidad de instrucciones leidas
    log_info(logger, "## PID: %u - Proceso Creado", pid);

    return proceso;
}

//OBTENER UNA INSTRUCCION DE LA LISTA DE INTRUCCIONES DEL PROCESO SEGUN EL PC 
 char* obtener_instruccion(uint32_t pid, uint32_t pc) {
    char* key = string_itoa(pid);

    pthread_mutex_lock(&mutex_procesos);
    t_proceso* proceso = dictionary_get(procesos, key);
    pthread_mutex_unlock(&mutex_procesos);
    free(key);

    if (proceso == NULL) {
        log_error(logger, "PID %d no encontrado", pid);
        return NULL;
    }
    
    if (pc >= list_size(proceso->instrucciones)) {
        log_warning(logger, "PC fuera de rango (PID %d, PC %d)", pid, pc);
        return NULL;
    }

    char* instruccion = list_get(proceso->instrucciones, pc);
    log_info(logger, "## PID: %u - Obtener instrucción: %u - Instrucción: %s", pid, pc, instruccion);


    
    // Aplicar delay de instruccion configurado
    if (retardo_instruccion > 0) {
        usleep(retardo_instruccion * 1000);
    }

    return instruccion;
}

//Le envio el contexto de ejecucion del proceso solicitado por la CPU, que incluye los registros y la tabla de segmentos del proceso
void enviar_contexto(int socket, Paquete* paquete) {
    uint32_t pid = buffer_leer_uint32(&paquete->payload); //leo el PID del buffer
    char* key = string_itoa(pid);
    
 //busco el proceso en el diccionario de procesos con el PID recibido
    pthread_mutex_lock(&mutex_procesos);
    t_proceso* proceso = dictionary_get(procesos, key);
    pthread_mutex_unlock(&mutex_procesos);
    
    if (proceso == NULL) {
        log_error(logger, "PID %u no encontrado", pid);
        free(key);
        return;
    }

    t_contexto_Proceso* contexto = proceso->contexto_de_ejecucion;

    //armo la respuesta con el contexto del proceso solicitado
    Paquete respuesta;
    respuesta.operacion = ENVIAR_CONTEXTO;
    crear_buffer(&respuesta.payload);
    buffer_agregar_registros(&respuesta.payload, &contexto->registros); //agrego los registros al buffer 

    //le envio los segmentos del proceso al buffer, primero la cantidad de segmentos y luego por cada segmento su id_segmento, base y limite
    uint32_t cantidad_segmentos = list_size(contexto->tabla_segmentos);

    //primero mando la cantidad de segmentos
    buffer_agregar_uint32(&respuesta.payload, cantidad_segmentos);

    //  luego cada segmento
    for (int i = 0; i < cantidad_segmentos; i++) {
        t_segmento* t_segmento = list_get(contexto->tabla_segmentos, i);

        buffer_agregar_uint32(&respuesta.payload, t_segmento->id_segmento);
        buffer_agregar_uint32(&respuesta.payload, t_segmento->base);
        buffer_agregar_uint32(&respuesta.payload, t_segmento->limite);
    }

    enviar_paquete(socket, &respuesta); //envio el buffer
    destruir_buffer(&respuesta.payload); //libero el buffer
    free(key);
}

//le envio la instruccion a la CPU, dado el PID y el PC de la instruccion solicitada que recibo en el buffer del paquete
void enviar_instruccion(int socket, Paquete* paquete) {
    //leo y guardo el pid y el pc del paquete recibido
    uint32_t pid = buffer_leer_uint32(&paquete->payload);
    uint32_t pc  = buffer_leer_uint32(&paquete->payload);

    char* instruccion = obtener_instruccion(pid, pc);

    // armo la respuesta
    Paquete respuesta;
    respuesta.operacion = ENVIAR_INSTRUCCION;

    crear_buffer(&respuesta.payload);
    buffer_agregar_string(&respuesta.payload, instruccion);
    enviar_paquete(socket, &respuesta);
    destruir_buffer(&respuesta.payload);
}

//registro un memory stick en la lista de memory sticks del kernel memory, con su socket, su tamaño y 
//su base global calculada a partir de los demás memory sticks ya registrados
void registrar_memory_stick(int socket, uint32_t tamanio, uint32_t ip, char *puerto_escucha) {
    
    t_memory_stick* stick = malloc(sizeof(t_memory_stick));

    stick->socket = socket;
    stick->tamanio = tamanio;

    // marcos(17/6): Necesito para la CPU saber a qué Memory Stick conectarme, y
    //               para eso tengo que saber la ip y el puerto de cada uno por
    //               separado. Tal vez incluso necesite que el MS me genere un
    //               ID único para poder distinguirlo de los demás
    stick->puerto_escucha = strdup(puerto_escucha); //agrego el strdup para asegurarme de que cada stick tenga su propia copia del string del puerto, por si se modifica el string original después de registrar el stick
    stick->ip = ip;
    
    t_hueco_de_memoria* hueco = malloc(sizeof(t_hueco_de_memoria));

    hueco->tamanio = tamanio;
    

    pthread_mutex_lock(&mutex_memoria);
    // marcos(17/6): yo hubiera creado un static uint32_t base_global = 0; y luego ir sumándole la base pero ya fue xd
    stick->base_global = calcular_base_global(tamanio);
    hueco->base = stick->base_global;
    //añado el hueco a la lista de huecos de memoria disponibles y la lista de Memory Sticks registrados en el Kernel Memory
    list_add(memory_sticks, stick);
    list_add(t_hueco_de_memorias, hueco);
    memoria_total += tamanio;
    //verifico si hay huecos contiguos 
    consolidar_huecos();
    pthread_mutex_unlock(&mutex_memoria);
   
    log_info(logger, "## Memory Stick de %u bytes Conectada", tamanio);

    char string_ip[INET_ADDRSTRLEN];
    log_debug(logger,"## Memory Stick registrado - Tamanio: %u - Base: %u - Dirección: %s:%s",
                     tamanio, stick->base_global, ip_a_string(ip, string_ip), puerto_escucha);
}


    // =========================
    // MANEJO DE HUECOS
    // =========================
//ordena la lista de huecos por su base global, de menor a mayor para facilitar la consolidacion de huecos contiguos
bool ordenar_por_base_huecos(void* baseMS1, void* baseMS2){
    t_hueco_de_memoria* hueco1 = baseMS1;
    t_hueco_de_memoria* hueco2 = baseMS2;

    return hueco1->base < hueco2->base;
}

//en el caso que los huecos sean contiguos, los une en uno solo
void consolidar_huecos(){

    //si hay menos de 2 huecos, no hay nada que consolidar y comparar
    if(list_size(t_hueco_de_memorias) < 2)
    return;

    // ordenar por base global para asegurar que los huecos estén en orden y así poder comparar cada hueco con el siguiente para ver si son contiguos
    list_sort(t_hueco_de_memorias, ordenar_por_base_huecos);

    int i = 0;

    while(i < list_size(t_hueco_de_memorias) - 1)
    {
        //obtengo un hueco y su siguiente
        t_hueco_de_memoria* hueco_actual = list_get(t_hueco_de_memorias, i);
        t_hueco_de_memoria* hueco_siguiente = list_get(t_hueco_de_memorias, i + 1);

        //calculo el fin del hueco actual (base + tamaño) para compararlo con la base del siguiente hueco y ver si son contiguos
        uint32_t fin_actual = hueco_actual->base + hueco_actual->tamanio;

        // son contiguos osea que luego del final del hueco actual, empieza el siguiente hueco
        if(fin_actual == hueco_siguiente->base)
        {
            //expando el hueco actual sumandole el tamaño del siguiente hueco
            hueco_actual->tamanio += hueco_siguiente->tamanio;
            
            //remuevo el siguiente hueco de la lista, ya que ahora el hueco actual lo incluye
            list_remove(t_hueco_de_memorias, i + 1);

            // libero su memoria
            free(hueco_siguiente);

            // NO incremento i porque quiero comparar el hueco actual ya expandido con el siguiente, por si hay mas huecos contiguos que se puedan seguir consolidando en uno solo
            //itera devuelta sobre el mismo hueco ya expandido
        }

        //como no eran contiguos, itero con el siguiente hueco
        else
        {
            
            i++;
        }
    }
}

//calculo la direccion base del memory stick respecto a la suma de los demas memory sticks ya registrados (podria haber una mejor forma pero K.I.S.S) :O
uint32_t calcular_base_global(uint32_t nuevo_tamanio) {
    uint32_t base = 0;

    for (int i = 0; i < list_size(memory_sticks); i++) {
        t_memory_stick* stick = list_get(memory_sticks, i);
        base += stick->tamanio;
    }
    return base;
}

///////// ALGORITMOS DE ASIGNACION DE SEGMENTOS EN MEMORIA REAL ///////////////

//busco el hueco mas chico donde entre el segmento
t_hueco_de_memoria* buscar_best_fit(uint32_t tamanio) {

    t_hueco_de_memoria* mejor_hueco = NULL;

    for (int i = 0; i < list_size(t_hueco_de_memorias); i++) {

        t_hueco_de_memoria* hueco = list_get(t_hueco_de_memorias, i);

        // si entra
        if (hueco->tamanio >= tamanio) {

            // primer candidato
            if (mejor_hueco == NULL) {
                mejor_hueco = hueco;
            }

            // mejor candidato (se busca el hueco mas chico)
            else if (hueco->tamanio < mejor_hueco->tamanio) {
                mejor_hueco = hueco;
            }
        }
    }

    return mejor_hueco;
}

//busco el hueco mas grande donde entre el segmento
t_hueco_de_memoria* buscar_worst_fit(uint32_t tamanio) {

    t_hueco_de_memoria* peor_hueco = NULL;

    for (int i = 0; i < list_size(t_hueco_de_memorias); i++) {

        t_hueco_de_memoria* hueco = list_get(t_hueco_de_memorias, i);

        // si entra
        if (hueco->tamanio >= tamanio) {

            // primer candidato
            if (peor_hueco == NULL) {
                peor_hueco = hueco;
            }

            // mejor candidato (se busca el hueco mas grande)
            else if (hueco->tamanio > peor_hueco->tamanio) {
                peor_hueco = hueco;
            }
        }
    }

    return peor_hueco;
}

// busco el memory stick correspondiente a una direccion logica global, comparando la direccion con el 
// rango de cada memory stick (base_global - base_global + tamanio) y retorno el memory stick que corresponda, o NULL si no se encuentra ninguno
t_memory_stick* buscar_stick(uint32_t direccion_global) {
    for (int i = 0; i < list_size(memory_sticks); i++) {
        t_memory_stick* stick = list_get(memory_sticks, i);

        if (direccion_global >= stick->base_global &&
            direccion_global < stick->base_global + stick->tamanio) {
            return stick;
        }
    }
    return NULL;
}
/*
//recibo el tamaño del Memory Stick que se conectò
//ya no hace falta con lo que hizo marcos pero igual lo dejo xd
uint32_t recibir_tamanio_ms(int socket) {
    Buffer buffer;
    recibir_buffer(socket, &buffer);
    uint32_t tamanio = buffer_leer_uint32(&buffer);
    destruir_buffer(&buffer);
    return tamanio;
}
*/
// Calculo el tamaño total de memoria principal/fisica y se lo envio al Kernel Scheduler
void avisar_tamanio_total(int socket_kernel_scheduler) {
    //preferi q inicie en 0 y calcule en funcion de los memory sticks conectados, asi no tengo q estar sumando y restando cada vez q se conecta o desconecta un memory stick.
    pthread_mutex_lock(&mutex_memoria);
    uint32_t tamanio_total = 0;

    //calculo el tamaño total de memoria disponible sumando el tamaño de cada memory stick registrado
    for (int i = 0; i < list_size(memory_sticks); i++) {
        t_memory_stick* stick = list_get(memory_sticks, i);
        tamanio_total += stick->tamanio;
    }
    pthread_mutex_unlock(&mutex_memoria);
    //armo el paquete con el tamaño total de memoria disponible
    Paquete paquete;
    paquete.operacion = ESPACIO_LIBRE;

    crear_buffer(&paquete.payload);
    buffer_agregar_uint32(&paquete.payload, tamanio_total);

    enviar_paquete(socket_kernel_scheduler, &paquete);
    destruir_buffer(&paquete.payload);
}

t_alloc_result crear_segmento(uint32_t pid, uint32_t id_segmento, uint32_t tamanio){
    
    // Buscar el proceso en el diccionario de procesos.
    char* key = string_itoa(pid);
    // Mutex al acceder al dicionario
    pthread_mutex_lock(&mutex_procesos);

    t_proceso* proceso = dictionary_get(procesos, key);
    
   

    free(key);

    if (proceso == NULL) {
        log_error(logger, "Error: No se encontró el proceso con PID %u", pid);
        // Libero el mutex ante un error
        pthread_mutex_unlock(&mutex_procesos);
        
        return ALLOC_ERROR_PID_NOT_FOUND;
    }

    // Buscamos el hueco libre (BEST/WORST FIT).
    t_hueco_de_memoria* hueco_elegido = NULL;

    // Mutex para modificar huecos y sticks
    pthread_mutex_lock(&mutex_memoria);

   

    if (strcmp(algoritmo_asignacion, "BEST") == 0) {
        hueco_elegido = buscar_best_fit(tamanio);
    } else if (strcmp(algoritmo_asignacion, "WORST") == 0) {
        hueco_elegido = buscar_worst_fit(tamanio);
    } else {
        log_error(logger, "Error: Estrategia de asignacion desconocida: %s", algoritmo_asignacion);
        pthread_mutex_unlock(&mutex_memoria);
        pthread_mutex_unlock(&mutex_procesos);
        return ALLOC_STRATEGY_NOT_FOUND;
    }

    // Asignar el segmento al proceso.
    if(hueco_elegido != NULL) {
        t_segmento* nuevo_segmento = malloc(sizeof(t_segmento));
        nuevo_segmento->id_segmento = id_segmento;
        nuevo_segmento->base = hueco_elegido->base;
        nuevo_segmento->limite = tamanio;
        nuevo_segmento->en_swap = false;
        nuevo_segmento->bloques_swap = NULL;

        list_add(proceso->contexto_de_ejecucion->tabla_segmentos, nuevo_segmento);

        // Actualizar el hueco elegido
        if (hueco_elegido->tamanio > tamanio) {
            hueco_elegido->base += tamanio;
            hueco_elegido->tamanio -= tamanio;
        } else {
            // calza perfecto

            list_remove_element(t_hueco_de_memorias, hueco_elegido);
    
            free(hueco_elegido);
        }
        log_info(logger, "## PID: %u - Segmento Creado %u - Tamaño: %u", pid, id_segmento, tamanio);
        pthread_mutex_unlock(&mutex_memoria);
        pthread_mutex_unlock(&mutex_procesos);
        return ALLOC_OK;
    }

    // No hay huecos disponibles. Evaluamos si podemos compactar o falta memoria.
    else {
        uint32_t total_libre = calcular_memoria_total_libre();

        if(total_libre >= tamanio)
        {
            log_info(logger,
                "## PID %u - MEM_ALLOC ID: %u requiere compactacion. "
                "(Total libre: %u, Solicitado: %u)",
                pid,
                id_segmento,
                total_libre,
                tamanio);

            pthread_mutex_unlock(&mutex_memoria);
            pthread_mutex_unlock(&mutex_procesos);

            return ALLOC_NEED_COMPACTION;
        }
        else
        {
            log_error(logger,
                "## PID: %u - Out Of Memory al intentar crear segmento Id: %u "
                "(Total libre: %u, Solicitado: %u)",
                pid,
                id_segmento,
                total_libre,
                tamanio);

            pthread_mutex_unlock(&mutex_memoria);
            pthread_mutex_unlock(&mutex_procesos);

            return ALLOC_OUT_OF_MEMORY;
        }
    }
}

uint32_t calcular_memoria_total_libre(void)
{
    uint32_t total_libre = 0;

    for(int i = 0; i < list_size(t_hueco_de_memorias); i++)
    {
        t_hueco_de_memoria* hueco = list_get(t_hueco_de_memorias, i);
        total_libre += hueco->tamanio;
    }

    return total_libre;
}

bool eliminar_segmento(uint32_t pid, uint32_t id_segmento){
    /**
     * TODO: Refactor en la busqueda del hueco_a_eliminar usando las commons 
     * Existe la funcion de commons void * 	list_remove_by_condition (t_list *self, bool(*condition)(void *))
     * Que remueve el primer elemento de la lista que haga que condition devuelva true.
     */
    // Buscar el proceso
    char* key = string_itoa(pid);
    // Mutex a procesos para modificar la tabla
    pthread_mutex_lock(&mutex_procesos);
    t_proceso* proceso = dictionary_get(procesos, key);
    free(key);

     if (proceso == NULL) {
        log_error(logger, "Error: No se encontró el proceso con PID %u", pid);
        // Ante un error lo liberamos
        pthread_mutex_unlock(&mutex_procesos);
        return false;
    }

    // Buscar el segmento de la lista de segmentos
    t_list* tabla = proceso->contexto_de_ejecucion->tabla_segmentos;
    t_segmento* segmento_a_eliminar = NULL;
    int index_a_eliminar;

    for(int i = 0; i < list_size(tabla); i++){
        t_segmento* segmento_iterado = list_get(tabla, i);
        if(segmento_iterado->id_segmento == id_segmento){
            segmento_a_eliminar = segmento_iterado;
            index_a_eliminar = i;
            break;
        }
    }

    // Validar que pasa si el segmento no existe
    if(segmento_a_eliminar == NULL){
        log_error(logger, "Error en eliminar segmento: No se encontró en PID %u el segmento ID %u solicitado",pid, id_segmento);
        // Ante un error liberamos el mutex
        pthread_mutex_unlock(&mutex_procesos);
        return false;
    }

    // Guardar los datos del segmento y eliminarlo de la tabla
    uint32_t base_global = segmento_a_eliminar->base;
    uint32_t tamanio = segmento_a_eliminar->limite;

    list_remove(tabla, index_a_eliminar);
    free(segmento_a_eliminar);
    // Liberamos el mutex de procesos
    pthread_mutex_unlock(&mutex_procesos);

    // Crear un hueco libre en la memoria global con el espacio liberado
    t_hueco_de_memoria* nuevo_hueco = malloc(sizeof(t_hueco_de_memoria));
    nuevo_hueco->base = base_global;
    nuevo_hueco->tamanio = tamanio;

    // Mutex a la lista de huecos de memoria
    pthread_mutex_lock(&mutex_memoria);
    list_add(t_hueco_de_memorias, nuevo_hueco);

    // consolidar y loggear
    consolidar_huecos();

    // Liberamos el mutex de memoria
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## PID %u - Segmento Eliminado %u - Tamaño %u - Base: %u", pid, id_segmento, tamanio, base_global);
    
    if (socket_kernel_scheduler != -1) {
    avisar_tamanio_total(socket_kernel_scheduler);
}
    return true;
}



//actualizo el contexto de ejecucion del proceso con los registros recibidos en el buffer del paquete, buscando el proceso por su PID recibido en el buffer del paquete
void actualizar_contexto(Paquete* paquete){
    //leo el PID del buffer
    uint32_t pid = buffer_leer_uint32(&paquete->payload);
    char* key = string_itoa(pid);
    //busco el proceso en el diccionario de procesos con el PID recibido
   
    pthread_mutex_lock(&mutex_procesos);
    t_proceso* proceso = dictionary_get(procesos, key);
    pthread_mutex_unlock(&mutex_procesos);
    if (proceso == NULL) {
        log_error(logger, "PID %u no encontrado", pid);
        free(key);
        return;
    }
    //leo y actualizo los registros del contexto del proceso con los registros recibidos en el buffer
    buffer_leer_registros(&paquete->payload, &proceso->contexto_de_ejecucion->registros);
    free(key);
}
//retorna el tamaño total de memoria libre
uint32_t memoria_total_libre()
{
    pthread_mutex_lock(&mutex_memoria);

    uint32_t total = calcular_memoria_total_libre();

    pthread_mutex_unlock(&mutex_memoria);

    return total;
}

//-----------------SWAP Y MANEJO DE MEMORIA VIRTUAL------------/////

// Suspende un proceso, desasignando sus segmentos de memoria física y guardando su contenido en SWAP
void suspender_proceso(uint32_t pid){
    char* key = string_itoa(pid);

    pthread_mutex_lock(&mutex_procesos);  
    t_proceso* proceso =dictionary_get(procesos, key);
    pthread_mutex_unlock(&mutex_procesos);  

    free(key);

    if(proceso == NULL)
    {
        log_error(logger,"PID %u inexistente",pid);

        return;
    }

    t_list* segmentos = proceso->contexto_de_ejecucion->tabla_segmentos;

    for(int i = 0; i < list_size(segmentos); i++){
        
        t_segmento* segmento = list_get(segmentos, i);

        if(!segmento->en_swap){

            suspender_segmento(segmento);

        }
    }

    log_info(logger,"## Proceso %u suspendido", pid);
    
}
// Desasigna el segmento de memoria física, lo marca como en SWAP y le asigna bloques libres de swap para almacenar su contenido
void suspender_segmento(t_segmento* segmento)
{
    segmento->bloques_swap = list_create();

    uint32_t bytes_restantes = segmento->limite;
    uint32_t desplazamiento = 0;

    while(bytes_restantes > 0)
    {
        uint32_t bloque_libre;

        if(!obtener_bloque_swap_libre(&bloque_libre))
        {
            log_error(logger,"No hay bloques libres en SWAP");

            return;
        }

        t_bloque_swap* bloque = malloc(sizeof(t_bloque_swap));

        bloque->numero_bloque = bloque_libre;

        if(bytes_restantes < tamanio_bloque)
        {
            bloque->tamanio = bytes_restantes;
        }
        else
        {
            bloque->tamanio = tamanio_bloque;
        }

        list_add(segmento->bloques_swap, bloque);
        log_debug(logger, "## [SWAP OUT] Segmento %u → bloque %u (%u bytes) desplazamiento=%u", segmento->id_segmento, bloque->numero_bloque, bloque->tamanio, desplazamiento);

        enviar_bloque_a_swap(bloque_libre,segmento->base + desplazamiento,bloque->tamanio);

        desplazamiento += bloque->tamanio;
        bytes_restantes -= bloque->tamanio;
    }

    segmento->en_swap = true;
    
    liberar_segmento_fisico(segmento);
}

//Copia bytes_a_copiar bytes de memoria física y escribilos en el bloque bloque_libre de SWAP.
void enviar_bloque_a_swap(uint32_t numero_bloque, uint32_t direccion_fisica, uint32_t cantidad_bytes) {
    // Lee los datos del MS usando la direccion fisica global
    bool error = false;
    void* datos = leer_memoria(0, direccion_fisica, cantidad_bytes, &error);
    if (error || datos == NULL) {
        log_error(logger, "Error leyendo datos para enviar a swap: dir_fisica=%u", direccion_fisica);
        return;
    }
    
    log_debug(logger, "Antes de mandar ESCRIBIR_BLOQUE_SWAP bloque=%u", numero_bloque);
    Paquete paquete;
    paquete.operacion = ESCRIBIR_BLOQUE_SWAP;
    crear_buffer(&paquete.payload);
    buffer_agregar_uint32(&paquete.payload, numero_bloque);
    buffer_agregar_uint32(&paquete.payload, cantidad_bytes);
    buffer_agregar(&paquete.payload, datos, cantidad_bytes);
    enviar_paquete(socket_swap, &paquete);
    destruir_buffer(&paquete.payload);

    log_debug(logger, "Paquete enviado, esperando OK_SWAP...");
    recibir_ok_swap();
    log_debug(logger, "OK_SWAP recibido!");
    free(datos);
}
// Desuspende un proceso, restaurando sus segmentos desde el SWAP
void desuspender_proceso(uint32_t pid){
    char* key = string_itoa(pid);

    pthread_mutex_lock(&mutex_procesos); 
    t_proceso* proceso = dictionary_get(procesos,key);
    pthread_mutex_unlock(&mutex_procesos); 

    free(key);

    if(proceso == NULL)
        return;

    t_list* segmentos =proceso->contexto_de_ejecucion->tabla_segmentos;

    for(int i = 0; i < list_size(segmentos); i++){

        t_segmento* segmento =list_get(segmentos, i);

        if(segmento->en_swap)
        {
            restaurar_segmento(segmento);
        }
    }

    log_info(logger,"## Proceso %u restaurado",pid);
}
// busco un bloque libre en el bitmap de swap, si encuentro uno lo marco como ocupado y retorno su numero, sino retorno false indicando que no hay bloques libres
void restaurar_segmento(t_segmento* segmento)
{
    if(!asignar_segmento_fisico(segmento)){
        return;
    }

    uint32_t desplazamiento = 0;

    for(int i = 0; i < list_size(segmento->bloques_swap); i++)
    {
        t_bloque_swap* bloque = list_get(segmento->bloques_swap, i);

        recuperar_bloque_de_swap(bloque->numero_bloque,segmento->base + desplazamiento,bloque->tamanio);

        liberar_bloque_swap(bloque->numero_bloque);

        desplazamiento += bloque->tamanio;
    }

    list_destroy_and_destroy_elements(segmento->bloques_swap,free);

    segmento->bloques_swap = NULL;
    segmento->en_swap = false;
}
// Copia cantidad_bytes bytes del bloque bloque_libre de SWAP y escribe en memoria física a partir de la direccion_fisica.
void recuperar_bloque_de_swap(uint32_t numero_bloque, uint32_t direccion_fisica, uint32_t cantidad_bytes) {
    // Pedir el bloque al Swap
    Paquete paquete;
    paquete.operacion = LEER_BLOQUE_SWAP;
    crear_buffer(&paquete.payload);
    buffer_agregar_uint32(&paquete.payload, numero_bloque);
    buffer_agregar_uint32(&paquete.payload, cantidad_bytes);
    enviar_paquete(socket_swap, &paquete);
    destruir_buffer(&paquete.payload);

    // Recibir los datos del Swap
    Paquete respuesta;
    recibir_paquete(socket_swap, &respuesta);
    void* datos = malloc(cantidad_bytes);
    buffer_leer(&respuesta.payload, datos, cantidad_bytes);
    destruir_buffer(&respuesta.payload);

    // Escribir los datos en el MS por socket usando la direccion fisica global
    escribir_memoria(0, direccion_fisica, datos, cantidad_bytes);
    free(datos);
}
// busco un bloque libre en el bitmap de swap, si encuentro uno lo marco como ocupado y retorno su numero, sino retorno false indicando que no hay bloques libres
bool obtener_bloque_swap_libre(uint32_t* numero_bloque) {
    pthread_mutex_lock(&mutex_bitmap_swap);

    if (bitmap_swap == NULL) {
        log_error(logger, "SWAP no conectado, no hay bitmap disponible");
        pthread_mutex_unlock(&mutex_bitmap_swap);
        return false;
    }

    uint32_t cantidad_bloques = tamanio_swap_total / tamanio_bloque;
    for (uint32_t i = 0; i < cantidad_bloques; i++) {
        if (!bitarray_test_bit(bitmap_swap, i)) {
            bitarray_set_bit(bitmap_swap, i);
            *numero_bloque = i;
            pthread_mutex_unlock(&mutex_bitmap_swap);
            return true;
        }
    }
    pthread_mutex_unlock(&mutex_bitmap_swap);
    return false;
}

// marco el bloque de swap como libre en el bitmap de swap, indicando que ya no esta ocupado y puede ser reutilizado
void liberar_bloque_swap(uint32_t numero_bloque) {
    pthread_mutex_lock(&mutex_bitmap_swap);

    bitarray_clean_bit(bitmap_swap, numero_bloque);

    pthread_mutex_unlock(&mutex_bitmap_swap);
}

// busco un hueco de memoria física disponible para asignar el segmento, si encuentro uno lo asigno al segmento y actualizo el hueco, sino retorno false indicando que no hay espacio para asignar el segmento
bool asignar_segmento_fisico(t_segmento* segmento)
{
    pthread_mutex_lock(&mutex_memoria);
    t_hueco_de_memoria* hueco = buscar_hueco(segmento->limite);

    if(hueco == NULL)
    {
        log_error(logger,"No hay espacio para restaurar segmento %u",segmento->id_segmento);
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    segmento->base = hueco->base;

    if(hueco->tamanio == segmento->limite){
        eliminar_hueco(hueco);
    }
    else{
        hueco->base += segmento->limite;
        hueco->tamanio -= segmento->limite;
    }

    pthread_mutex_unlock(&mutex_memoria);
    return true;
}

// libero el espacio de memoria física ocupado por el segmento, creando un nuevo hueco con la base y tamaño del segmento liberado, y luego consolidando los huecos para unir los contiguos
void liberar_segmento_fisico(t_segmento* segmento)
{
    t_hueco_de_memoria* hueco = malloc(sizeof(t_hueco_de_memoria));

    hueco->base = segmento->base;
    hueco->tamanio = segmento->limite;

    pthread_mutex_lock(&mutex_memoria); 
    list_add(t_hueco_de_memorias, hueco);

    consolidar_huecos();
    pthread_mutex_unlock(&mutex_memoria); 
}

void recibir_ok_swap(void)
{
    Paquete respuesta;

    recibir_paquete(socket_swap,&respuesta);

    if(respuesta.operacion != OK_SWAP)
    {
        log_error(logger,"Respuesta inesperada de SWAP");
    }

    destruir_buffer(&respuesta.payload);
}
// busco un hueco de memoria disponible para asignar el segmento, dependiendo del algoritmo de asignacion configurado (BEST FIT /WORST FIT), y retorno el hueco encontrado o NULL si no se encuentra ninguno
t_hueco_de_memoria* buscar_hueco(uint32_t tamanio){
    if(strcmp(algoritmo_asignacion, "BEST") == 0)
        return buscar_best_fit(tamanio);

    if(strcmp(algoritmo_asignacion, "WORST") == 0)
        return buscar_worst_fit(tamanio);

    return NULL;
}

void eliminar_hueco(t_hueco_de_memoria* hueco)
{
    list_remove_element(t_hueco_de_memorias, hueco);
    free(hueco);
}

// ESCRITURA DE DATOS EN MEMORIA

bool escribir_memoria(uint32_t pid, uint32_t direccion_fisica, void* bytes_a_escribir, uint32_t tamanio) {

    pthread_mutex_lock(&mutex_memoria);

    
    log_info(logger, "## PID: %u - Escritura - Dir. Física: %u - Tamaño: %u", pid, direccion_fisica, tamanio);
    
    // Algoritmo de fragmentacion y acceso a memory sticks
    uint32_t dir_actual = direccion_fisica;
    uint32_t restante = tamanio;
    uint32_t bytes_escritos = 0;

    while(restante > 0) {
        t_memory_stick* stick = buscar_stick(dir_actual);
        if(stick == NULL){
            log_error(logger, "Error: Dirección física global %u no pertenece a ningun Memory Stick", dir_actual);
            pthread_mutex_unlock(&mutex_memoria);
            return false;
        }

        uint32_t disponibles = (stick->base_global + stick->tamanio) - dir_actual;
        uint32_t a_escribir = (restante < disponibles) ? restante : disponibles;
        uint32_t dir_local = dir_actual - stick->base_global;
        
        // Enviar paquete de escritura al ms
        Paquete peticion;
        crear_paquete(&peticion, OP_ESCRIBIR_MEMORY_STICK);
        buffer_agregar_uint32(&peticion.payload, dir_local);
        buffer_agregar_uint32(&peticion.payload, a_escribir);
        buffer_agregar(&peticion.payload, (uint8_t*)bytes_a_escribir + bytes_escritos, a_escribir);

        log_debug(logger, "## [ESCRITURA EN MEMORY STICK] direccion_en_stick=%u bytes=%u socket_stick=%d",dir_local, a_escribir, stick->socket);
        if (!enviar_paquete(stick->socket, &peticion)) {
            liberar_paquete(&peticion);
            manejar_desconexion_memory_stick(stick->socket);
            pthread_mutex_unlock(&mutex_memoria);
            return false;
        }
        liberar_paquete(&peticion);

        // Recibir confirmacion de escritura del ms
        Paquete respuesta;
        if (!esperar_paquete(&respuesta, EXITO_ESCRITURA, stick->socket)) {
            manejar_desconexion_memory_stick(stick->socket);
            pthread_mutex_unlock(&mutex_memoria);
            return false;
        }
        liberar_paquete(&respuesta);
        bytes_escritos += a_escribir;
        dir_actual += a_escribir;
        restante -= a_escribir;
    }
    pthread_mutex_unlock(&mutex_memoria);
    return true;
}

/**
 * Buscar Segmento por su ID
 */

/**
    * @brief Buscar segmento por su ID. 
    * @param proceso Proceso que tiene en su contexto de ejecucion su tabla de segmentos
    * @param id_segmento ID del segmento que estamos buscando
    * @return El segmento encontrado o NULL si no lo encuentra
*/
// static t_segmento* buscar_segmento(t_proceso* proceso, uint32_t id_segmento){
//     t_list* tabla = proceso->contexto_de_ejecucion->tabla_segmentos;
//     for (int i = 0; i < list_size(tabla); i++){
//         t_segmento* segmento_buscado = list_get(tabla, i);
//         if(segmento_buscado->id_segmento == id_segmento){
//             return segmento_buscado;
//         }
//     }
//     return NULL;
// }

//LECTURA DE DATOS EN MEMORIA
void* leer_memoria(uint32_t pid, uint32_t direccion_fisica, uint32_t tamanio, bool* error_acceso) {

    *error_acceso = false;

    // Mutex para proteger la memoria global bloqueo antes de liberar para no causar deadlock
    pthread_mutex_lock(&mutex_memoria);
    
    void* buffer_resultado = malloc(tamanio);
    uint32_t bytes_leidos = 0;

    log_info(logger, "## PID: %u - Lectura - Dir. Física Global: %u - Tamaño: %u", pid, direccion_fisica, tamanio);


    // Algoritmo de fragmentacion y acceso a memory sticks
    // La fragmentacion es necesaria para identificar cuando una lectura o escritura
    // sobrepasa los limites fisicos del memory stick.
    uint32_t dir_actual = direccion_fisica;
    uint32_t restante = tamanio;

    while(restante > 0) {
        t_memory_stick* stick = buscar_stick(dir_actual);
        if(stick == NULL){
            log_error(logger, "Error: Dirección física global %u no pertenece a ningun Memory Stick", dir_actual);
            free(buffer_resultado);
            *error_acceso = true;
            pthread_mutex_unlock(&mutex_memoria);
            return NULL;
        }

        uint32_t disponibles = (stick->base_global + stick->tamanio) - dir_actual;
        uint32_t a_leer = (restante < disponibles) ? restante : disponibles;
        uint32_t dir_local = dir_actual - stick->base_global;

        // Aritmetica de punteros directamente sobre el buffer de la salida
        uint8_t* destino_actual = (uint8_t*)buffer_resultado + bytes_leidos;

        // Envio del paquete de lectura al ms
        Paquete peticion;
        crear_paquete(&peticion, OP_LEER_MEMORY_STICK);
        buffer_agregar_uint32(&peticion.payload, dir_local);
        buffer_agregar_uint32(&peticion.payload, a_leer);

        log_debug(logger, "## [LECTURA EN MEMORY STICK] direccion_en_stick=%u bytes=%u socket_stick=%d",dir_local, a_leer, stick->socket);
        if (!enviar_paquete(stick->socket, &peticion)) {
            liberar_paquete(&peticion);
            manejar_desconexion_memory_stick(stick->socket);
            free(buffer_resultado);
            *error_acceso = true;
            pthread_mutex_unlock(&mutex_memoria);
            return NULL;
        }
        liberar_paquete(&peticion);

        // Recepcion de los datos enviados por el ms
        Paquete respuesta;
        if (!esperar_paquete(&respuesta, EXITO_LECTURA, stick->socket)) {
            manejar_desconexion_memory_stick(stick->socket);
            free(buffer_resultado);
            *error_acceso = true;
            pthread_mutex_unlock(&mutex_memoria);
            return NULL;
        }
        buffer_leer(&respuesta.payload, destino_actual, a_leer);
        liberar_paquete(&respuesta);
        

        bytes_leidos += a_leer;
        dir_actual += a_leer;
        restante -= a_leer;
    }
    pthread_mutex_unlock(&mutex_memoria);
    return buffer_resultado;
}

///////////////////////LIBERACION DE MEMORIA/////////////////////

//libera la memoria de una instruccion pasada por parametro
void liberar_instruccion(void* instruccion){
    free(instruccion);
}
//libera toda la memoria ocupada por un proceso, incluyendo sus segmentos en memoria física y bloques en swap, y lo elimina del diccionario de procesos
void finalizar_proceso(uint32_t pid) {
    char* key = string_itoa(pid);

    pthread_mutex_lock(&mutex_procesos);
    t_proceso* proceso = dictionary_remove(procesos, key); // remove saca del diccionario y retorna el valor
    pthread_mutex_unlock(&mutex_procesos);
    free(key);

    if (proceso == NULL) {
        log_error(logger, "PID %u no encontrado para finalizar", pid);
        return;
    }

    // Liberar huecos de segmentos que esten en memoria fisica
    t_list* tabla = proceso->contexto_de_ejecucion->tabla_segmentos;
    for (int i = 0; i < list_size(tabla); i++) {
        t_segmento* seg = list_get(tabla, i);
        if (!seg->en_swap) {
            t_hueco_de_memoria* hueco = malloc(sizeof(t_hueco_de_memoria));
            hueco->base    = seg->base;
            hueco->tamanio = seg->limite;
            pthread_mutex_lock(&mutex_memoria);
            list_add(t_hueco_de_memorias, hueco);
            consolidar_huecos();
            pthread_mutex_unlock(&mutex_memoria);
        }
        // Si esta en swap, liberar los bloques del bitmap
        if (seg->en_swap && seg->bloques_swap != NULL) {
            for (int j = 0; j < list_size(seg->bloques_swap); j++) {
                t_bloque_swap* bloque = list_get(seg->bloques_swap, j);
                liberar_bloque_swap(bloque->numero_bloque);
            }
            list_destroy_and_destroy_elements(seg->bloques_swap, free);
        }
        
       
        free(seg);
    }
    list_destroy(tabla);

    free(proceso->path_instrucciones);
    list_destroy_and_destroy_elements(proceso->instrucciones, liberar_instruccion);
    free(proceso->contexto_de_ejecucion);
    free(proceso);

    log_info(logger, "## PID: %u - Proceso Finalizado", pid);

    if (socket_kernel_scheduler != -1) {
        avisar_tamanio_total(socket_kernel_scheduler);
    }
}

//libera toda la memoria ocupada por un proceso
void destruir_proceso(void* p) {
 
    // las estructuras de commons utilizan punteros genéricos (void*), 
    //por lo que es necesario convertirlos al tipo t_proceso* para poder acceder al proceso 
    //esto lo hize para en la funcion liberar_procesos, poder usarla directamente en dictionary_destroy_and_destroy_elements, que recibe una funcion de liberacion de memoria 
    // y la debe recibir como un puntero generico (void*) 
    t_proceso* proceso = (t_proceso*) p;
    free(proceso->path_instrucciones);

    list_destroy_and_destroy_elements(proceso->instrucciones, liberar_instruccion);
    
    // Liberar segmentos, incluyendo bloques_swap si están en swap
    t_list* tabla = proceso->contexto_de_ejecucion->tabla_segmentos;
    for (int i = 0; i < list_size(tabla); i++) {
        t_segmento* seg = list_get(tabla, i);
        if (seg->en_swap && seg->bloques_swap != NULL) {
            // Liberar los bits del bitmap también
            for (int j = 0; j < list_size(seg->bloques_swap); j++) {
                t_bloque_swap* bloque = list_get(seg->bloques_swap, j);
                liberar_bloque_swap(bloque->numero_bloque);
            }
            list_destroy_and_destroy_elements(seg->bloques_swap, free);
        }
        free(seg);
    }
    list_destroy(tabla);

    // liberar tabla de segmentos (si está vacía igual ok)
    //list_destroy(proceso->contexto_de_ejecucion->tabla_segmentos);

    free(proceso->contexto_de_ejecucion);
    free(proceso);
}

//libera toda la memoria ocupada por todos los procesos
void liberar_procesos() {
    //libera la memoria de cada proceso del diccionario y luego el propio diccionario
    dictionary_destroy_and_destroy_elements(procesos, destruir_proceso);
}

void destruir_memory_stick(void* stick) {
    // convertir el puntero genérico a t_memory_stick* para acceder a sus campos
    t_memory_stick* memory_stick = (t_memory_stick*) stick;

    free(memory_stick->puerto_escucha);
    free(memory_stick);
}

/**
 * Copia Bytes directamente de una direccion fisica global a otra
 */
static void copiar_memoria_fisica(uint32_t origen_global, uint32_t destino_global, uint32_t tamanio){
    if( origen_global == destino_global || tamanio == 0) return;

    // Reservar buffer temporal para almacenar los bytes
    void* buffer = malloc(tamanio);

    // Leer los bytes simulando la lectura fragmentada
    uint32_t dir_act = origen_global;
    uint32_t rest = tamanio;
    uint32_t leidos = 0;

    while( rest > 0 ) {
        t_memory_stick* stick = buscar_stick(dir_act);
        
        if(stick == NULL){
            log_error(logger,"Error en compactacion: Direccion origen %u fuera de rango", dir_act);
            free(buffer);
            return;
        }

        uint32_t disp = (stick->base_global + stick->tamanio) - dir_act;
        uint32_t a_leer =  (rest < disp) ? rest : disp;
        uint32_t dir_local = dir_act - stick->base_global;

        // Enviar pedido de lectura al stick
        Paquete peticion;
        crear_paquete(&peticion, OP_LEER_MEMORY_STICK);
        buffer_agregar_uint32(&peticion.payload, dir_local);
        buffer_agregar_uint32(&peticion.payload, a_leer);
        enviar_paquete(stick->socket, &peticion);
        liberar_paquete(&peticion);

        // Esperar respuesta de la lectura del stick
        Paquete respuesta;
         if (!esperar_paquete(&respuesta, EXITO_LECTURA, stick->socket)) {
            manejar_desconexion_memory_stick(stick->socket);
            free(buffer);
            return;
        }
        // Copiar los datos del paquete al buffer temporal
        buffer_leer(&respuesta.payload, (uint8_t*)buffer+leidos, a_leer);
        liberar_paquete(&respuesta);

        leidos += a_leer;
        dir_act += a_leer;
        rest -= a_leer;
    }

    // Escribir bytes en la direccion destino
    dir_act = destino_global;
    rest = tamanio;
    uint32_t escritos = 0;
    
    while ( rest > 0 ) {
        t_memory_stick* stick = buscar_stick(dir_act);

            if(stick == NULL) {
                log_error(logger, "Error en compactación: Dirección destino %u fuera de rango", dir_act);
                free(buffer);
                return;
            }

        uint32_t disp = (stick->base_global + stick->tamanio) - dir_act;
        uint32_t a_escribir = (rest < disp) ? rest : disp;
        uint32_t dir_local = dir_act - stick->base_global;

        // Enviar pedido de escritura al stick
        Paquete peticion;
        crear_paquete(&peticion, OP_ESCRIBIR_MEMORY_STICK);
        buffer_agregar_uint32(&peticion.payload, dir_local);
        buffer_agregar_uint32(&peticion.payload, a_escribir);
        buffer_agregar(&peticion.payload, (uint8_t*)buffer + escritos, a_escribir);
        enviar_paquete(stick->socket, &peticion);
        liberar_paquete(&peticion);
  


        // Esperar confirmacion de escritura del stick
        Paquete respuesta;
        if (!esperar_paquete(&respuesta, EXITO_ESCRITURA, stick->socket)) {
            manejar_desconexion_memory_stick(stick->socket);
            free(buffer);
            return;
        }
        liberar_paquete(&respuesta);

        escritos += a_escribir;
        dir_act += a_escribir;
        rest -= a_escribir;
    }

    free(buffer);

}

/**
 * Funcion para comparar segmentos de menor a mayor
 */
static bool ordenar_segmentos_por_base(void* s1, void* s2){
    return ((t_segmento*)s1)->base < ((t_segmento*)s2)->base;
}

static t_list* _lista_segmentos_temporal;
/**
 * Funcion auxiliar para juntar todos los segmentos activos de una lista
 */
static void _recolectar_segmentos_diccionario(char* key, void* value){
    t_proceso* proceso = (t_proceso*) value;
    t_list* tabla = proceso->contexto_de_ejecucion->tabla_segmentos;

    for (int i = 0; i < list_size(tabla); i++){
        list_add(_lista_segmentos_temporal, list_get(tabla, i));
    }
}

/**
 * Compactacion de la memoria:
 */
void realizar_compactacion(void) {
    /**
     * TODO: Consultar si los segmentos NO pueden compartirse por dos procesos distintos
     */
    log_info(logger, "## Iniciando compactacion fisica de memoria... ");

    //Aplico los mutex
    pthread_mutex_lock(&mutex_procesos);
    pthread_mutex_lock(&mutex_memoria);



    t_list* segmentos_activos = list_create();

    // Setear la lista acumuladora
    _lista_segmentos_temporal = segmentos_activos;

    dictionary_iterator(procesos, _recolectar_segmentos_diccionario);

    // Ordenar los segmentos de menor a mayor base fisica global
    list_sort(segmentos_activos, ordenar_segmentos_por_base);

    // Compactar los segmentos de forma contigua hacia la izquierda
    // Asumimos primer proxima base libre en la posicion 0
    uint32_t proxima_base_libre = 0;

    for (int i = 0; i < list_size(segmentos_activos); i++){
        t_segmento* segmento = list_get(segmentos_activos, i);

        // Si no esta en la proxima base libre, lo muevo
        if(segmento->base != proxima_base_libre){
            log_info(logger, "## Compactacion: Desplazando segmento ID %u de base %u a base %u (tamaño %u)", segmento->id_segmento, segmento->base, proxima_base_libre, segmento->limite);

            // Mover fisicamente los datos por red usando la base origen real antes de pisarla
            copiar_memoria_fisica(segmento->base, proxima_base_libre, segmento->limite);



            // Actualizo la base del segmento
            segmento->base = proxima_base_libre; 
        }

        // Actualizo la proxima base libre
        proxima_base_libre += segmento->limite;
    }

    // Liberar la lista temporal
    list_destroy(segmentos_activos);

    // Reconstruir la lista global de huecos libres
    // Primero debo limpiar todos los huecos anteriores que estaban fragmentados
    list_clean_and_destroy_elements(t_hueco_de_memorias, free);

    // Creo el hueco libre unificado si es que queda espacio
    uint32_t tam_libre_total = memoria_total - proxima_base_libre;

    if(tam_libre_total > 0){
        t_hueco_de_memoria* gran_hueco = malloc(sizeof(t_hueco_de_memoria));
        gran_hueco->base = proxima_base_libre;
        gran_hueco->tamanio = tam_libre_total;
        list_add(t_hueco_de_memorias, gran_hueco);

        log_info(logger, "## Compactacion: Gran hueco libre consolidado en base %u de tamaño %u", proxima_base_libre, tam_libre_total);
    }

    // Aplicar el retardo delay de la configuracion
    if(retardo_compactacion > 0){
        usleep(retardo_compactacion * 1000);
    }

    pthread_mutex_unlock(&mutex_memoria);
    pthread_mutex_unlock(&mutex_procesos);

    log_info(logger, "## Compactacion de memoria finalizada");
}


void desregistrar_memory_stick(int socket_descriptor) {
    pthread_mutex_lock(&mutex_memoria);

    t_memory_stick* stick_a_remover = NULL;
    int index = -1;

    for (int i = 0; i < list_size(memory_sticks); i++) {
        t_memory_stick* stick = list_get(memory_sticks, i);
        if (stick->socket == socket_descriptor) {
            stick_a_remover = stick;
            index = i;
            break;
        }
    }

    if (stick_a_remover == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return;
    }

    memoria_total -= stick_a_remover->tamanio;
    list_remove(memory_sticks, index);

    // Recalcular bases de todos los sticks restantes
    uint32_t base_acumulada = 0;
    for (int i = 0; i < list_size(memory_sticks); i++) {
        t_memory_stick* stick = list_get(memory_sticks, i);
        stick->base_global = base_acumulada;
        base_acumulada += stick->tamanio;
    }

    // Una vez que recalculamos las bases de los sticks que quedan debemos consolidar
    /**
     * TODO: No estoy seguro si el consolidar está protegido o si deberia estar dentro del lock del mutex.
     */
    consolidar_huecos();
    
    pthread_mutex_unlock(&mutex_memoria);


    log_error(logger, "## Memory Stick desconectado - Base: %u Tamanio: %u",
              stick_a_remover->base_global, stick_a_remover->tamanio);

    destruir_memory_stick(stick_a_remover);
}

// Al recibir Ctrl+C, cerramos el socket servidor.
// Esto hace que accept() falle inmediatamente con un error,
// lo cual desbloquea el esperar_cliente y permite salir del loop.
// No podemos llamar funciones complejas aqui, pero close() esta permitido
// en signal handlers segun POSIX.
static void manejador_sigint(int sig) {
    km_ejecutando = 0;

    /*// Primero avisar a todos los MS
    // No tomamos mutex en signal handler pero en este punto
    // es seguro porque vamos a cerrar todo
    if (memory_sticks != NULL) {
        for (int i = 0; i < list_size(memory_sticks); i++) {
            t_memory_stick* stick = list_get(memory_sticks, i);
            if (stick->socket != -1) {
                Paquete aviso;
                aviso.operacion = BSOD;
                crear_buffer(&aviso.payload);
                enviar_paquete(stick->socket, &aviso);
                destruir_buffer(&aviso.payload);
            }
        }
    }
    
    // Avisar al Swap
    if (socket_swap != -1) {
        Paquete aviso;
        aviso.operacion = BSOD;
        crear_buffer(&aviso.payload);
        enviar_paquete(socket_swap, &aviso);
        destruir_buffer(&aviso.payload);
    }
    */
    // Cerrar el servidor al final para desbloquear el accept()
    close(socket_servidor);
}


// Registra el manejador de señales y retorna un puntero a la flag de ejecucion.
// Se llama una sola vez al inicio del main, antes del loop.
volatile sig_atomic_t* inicializar_señales(void) {
    signal(SIGINT, manejador_sigint);
    signal(SIGPIPE, SIG_IGN); // evita crash si un socket se cierra mientras escribimos
    return &km_ejecutando;
}

