#include "km_base.h"

t_dictionary* procesos;
t_list* memory_sticks;
t_list* t_hueco_de_memorias;
uint32_t memoria_total;
Paquete paquete;
pthread_mutex_t mutex_procesos  = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_memoria   = PTHREAD_MUTEX_INITIALIZER;

uint32_t tamanio_bloque;
uint32_t tamanio_swap_total;
t_bitarray* bitmap_swap = NULL;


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
        free(proceso);
        return NULL;
    }
    free(path_completo);

    // Lee las líneas del archivo de pseudocodigo 
    char* linea = NULL; //getline si recibe el primer parametro como null, asigna memoria dinamicamente con malloc
    size_t len = 0; //si el segundo parametro es 0, getline asigna memoria y actualiza el valor con el tamaño asignado
    //en vez de usar getline se podia con fgets, pero el buffer debia asignarle un limite a leer por linea, abierto a sugerencias
    while (getline(&linea, &len, file) != -1)  {
        string_trim_right(&linea); //remueve los espacios en blanco al final de la linea, incuyendo el /n que indica el fin de una instruccion
        char* instruccion = string_duplicate(linea); //la instruccion leida se guarda en instruccion 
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

    // Loggear la creacion del proceso y la cantidad de instrucciones leidas
    log_info(logger, "Proceso %d creado con %d instrucciones", pid, list_size(proceso->instrucciones));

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
    log_info(logger, "PID %d - PC %d → %s", pid, pc, instruccion);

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
void registrar_memory_stick(int socket, uint32_t tamanio) {
    
    t_memory_stick* stick = malloc(sizeof(t_memory_stick));

    stick->socket = socket;
    stick->tamanio = tamanio;
    stick->base_global = calcular_base_global(tamanio);
    
    

    
    t_hueco_de_memoria* hueco = malloc(sizeof(t_hueco_de_memoria));

    hueco->base = stick->base_global;
    hueco->tamanio = tamanio;
    
    
    pthread_mutex_lock(&mutex_memoria);
    //añado el hueco a la lista de huecos de memoria disponibles y la lista de Memory Sticks registrados en el Kernel Memory
    list_add(memory_sticks, stick);
    list_add(t_hueco_de_memorias, hueco);
    
    //verifico si hay huecos contiguos 
    consolidar_huecos();
    pthread_mutex_unlock(&mutex_memoria);
   
    log_info(logger,"## Memory Stick registrado - Tamanio: %u - Base: %u", tamanio, stick->base_global);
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


void actualizar_contexto(Paquete* paquete){
    //leo el PID del buffer
    uint32_t pid = buffer_leer_uint32(&paquete->payload);
    char* key = string_itoa(pid);
    //busco el proceso en el diccionario de procesos con el PID recibido
    pthread_mutex_lock(&mutex_procesos);
    t_proceso* proceso = dictionary_get(procesos, key);
    
    if (proceso == NULL) {
        log_error(logger, "PID %u no encontrado", pid);
        free(key);
        return;
    }
    pthread_mutex_unlock(&mutex_procesos);
    //leo y actualizo los registros del contexto del proceso con los registros recibidos en el buffer
    buffer_leer_registros(&paquete->payload, &proceso->contexto_de_ejecucion->registros);
    free(key);
}

//simplemente recorro la lista de huecos de memoria disponibles y sumo el tamaño de cada hueco para obtener el total de memoria libre disponible
uint32_t memoria_total_libre() {

    pthread_mutex_lock(&mutex_memoria);
    uint32_t total = 0;

    for (int i = 0; i < list_size(t_hueco_de_memorias); i++) {
        t_hueco_de_memoria* hueco = list_get(t_hueco_de_memorias, i);
        total += hueco->tamanio;
    }

    pthread_mutex_unlock(&mutex_memoria);
    return total;
}

//-----------------SWAP Y MANEJO DE MEMORIA VIRTUA------------/////


void suspender_proceso(uint32_t pid){
    char* key = string_itoa(pid);

    t_proceso* proceso =dictionary_get(procesos, key);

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

void suspender_segmento(t_segmento* segmento)
{
    segmento->bloques_swap = list_create();

    uint32_t bytes_restantes = segmento->limite;

    uint32_t desplazamiento = 0;

    while(bytes_restantes > 0){

        uint32_t bloque_libre = obtener_bloque_swap_libre();

        t_bloque_swap* bloque = malloc(sizeof(t_bloque_swap));

        bloque->numero_bloque = bloque_libre;

        list_add(segmento->bloques_swap,bloque);

        uint32_t bytes_a_copiar;

        if(bytes_restantes < tamanio_bloque){

            bytes_a_copiar = bytes_restantes;
        }
        else{
            bytes_a_copiar = tamanio_bloque;
        }

        enviar_bloque_a_swap(bloque_libre,segmento->base + desplazamiento, bytes_a_copiar);
        
        //actualizo el desplazamiento y los bytes restantes del segmento, para seguir copiando el resto del segmento en bloques de swap hasta que se complete todo el segmento
        desplazamiento += bytes_a_copiar;

        bytes_restantes -= bytes_a_copiar;
    }

    segmento->en_swap = true;

    liberar_segmento_fisico(segmento);
}

//Copia bytes_a_copiar bytes de memoria física y escribilos en el bloque bloque_libre de SWAP.
void enviar_bloque_a_swap(uint32_t numero_bloque, uint32_t direccion_logica, uint32_t cantidad_bytes){

    t_memory_stick* stick =buscar_stick(direccion_logica);

    uint32_t base_local = direccion_logica -stick->base_global;

    void* datos = stick->memoria_asignada + base_local;

    Paquete paquete;

    paquete.operacion  = ESCRIBIR_BLOQUE_SWAP;

    crear_buffer(&paquete.payload);

    buffer_agregar_uint32(&paquete.payload,numero_bloque);

    buffer_agregar_uint32(&paquete.payload,cantidad_bytes);

    buffer_agregar(&paquete.payload,datos,cantidad_bytes);

    enviar_paquete(socket_swap,&paquete);

    destruir_buffer(&paquete.payload);

    recibir_ok_swap();
}


void desuspender_proceso(uint32_t pid)
{
    char* key = string_itoa(pid);

    t_proceso* proceso = dictionary_get(procesos,key);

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

void restaurar_segmento(t_segmento* segmento)
{
    asignar_segmento_fisico(segmento);

    uint32_t desplazamiento = 0;

    for(int i = 0;i < list_size(segmento->bloques_swap);i++){

        t_bloque_swap* bloque =list_get(segmento->bloques_swap,i);

        uint32_t bytes_restantes =segmento->limite -desplazamiento;

        uint32_t bytes_a_leer;

        if(bytes_restantes < tamanio_bloque){
            bytes_a_leer = bytes_restantes;
        }
        else{
            bytes_a_leer = tamanio_bloque;
        }

        recuperar_bloque_de_swap(bloque->numero_bloque,segmento->base +desplazamiento,bytes_a_leer);

        liberar_bloque_swap(bloque->numero_bloque);

        desplazamiento += bytes_a_leer;
    }

    list_destroy_and_destroy_elements(segmento->bloques_swap,free);

    segmento->bloques_swap = NULL;

    segmento->en_swap = false;
}

void recuperar_bloque_de_swap(uint32_t numero_bloque,uint32_t direccion_logica,uint32_t cantidad_bytes)
{
    Paquete paquete;

    paquete.operacion = LEER_BLOQUE_SWAP;

    crear_buffer(&paquete.payload);

    buffer_agregar_uint32(&paquete.payload, numero_bloque);

    enviar_paquete(socket_swap,&paquete);

    destruir_buffer(&paquete.payload);

    Paquete respuesta;

    recibir_paquete(socket_swap,&respuesta);

    void* datos = malloc(cantidad_bytes);

    buffer_leer(&respuesta.payload,datos,cantidad_bytes);

    destruir_buffer(&respuesta.payload);

    t_memory_stick* stick =buscar_stick(direccion_logica);

    uint32_t base_local =direccion_logica -stick->base_global;

    memcpy(stick->memoria_asignada +base_local, datos ,cantidad_bytes);

    free(datos);
}

uint32_t obtener_bloque_swap_libre(){
    
    uint32_t cantidad_bloques = tamanio_swap_total / tamanio_bloque;

    for(uint32_t i = 0; i < cantidad_bloques; i++)
    {
        if(!bitarray_test_bit(bitmap_swap, i))
        {
            bitarray_set_bit(bitmap_swap, i);

            return i;
        }
    }

    return UINT32_MAX;
}

void liberar_bloque_swap(uint32_t numero_bloque){

    bitarray_clean_bit(bitmap_swap,numero_bloque);

}

void asignar_segmento_fisico(t_segmento* segmento)
{
    t_hueco_de_memoria* hueco = buscar_hueco(segmento->limite);

    if(hueco == NULL)
    {
        log_error(logger,"No hay espacio para restaurar segmento");
        return;
    }

    segmento->base = hueco->base;

    // Si el hueco coincide exactamente con el tamaño del segmento,
    // se elimina por completo
    if(hueco->tamanio == segmento->limite)
    {
        eliminar_hueco(hueco);
    }
    else
    {
        // Si sobra espacio, se reduce el hueco.
        hueco->base += segmento->limite;
        hueco->tamanio -= segmento->limite;
    }
}

void liberar_segmento_fisico(t_segmento* segmento)
{
    t_hueco_de_memoria* hueco = malloc(sizeof(t_hueco_de_memoria));

    hueco->base = segmento->base;
    hueco->tamanio = segmento->limite;

    list_add(t_hueco_de_memorias, hueco);

    consolidar_huecos();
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
u_int64_t escribir_memoria(uint32_t direccion_logica, uint32_t tamanio) {

    //TO DO IMPLEMENTACION (esta funcion alcanza para el 1er checkpoint)
    log_info(logger, "Pedido de escritura - Direccion lógica: %u - Tamaño: %u bytes", direccion_logica, tamanio);
     return 0;
}

//LECTURA DE DATOS EN MEMORIA
u_int64_t leer_memoria(uint32_t direccion_logica, uint32_t tamanio) {

    log_info(logger,"Pedido de lectura - Direccion lógica: %u - Tamaño: %u bytes", direccion_logica, tamanio);
     //TO DO IMPLEMENTACION (esta funcion alcanza para el 1er checkpoint)
    return 0;
}

///////////////////////LIBERACION DE MEMORIA/////////////////////

//libera la memoria de una instruccion pasada por parametro
void liberar_instruccion(void* instruccion){
    free(instruccion);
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

    // liberar tabla de segmentos (si está vacía igual ok)
    list_destroy(proceso->contexto_de_ejecucion->tabla_segmentos);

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

    //libera la memoria asignada al Memory Stick
    free(memory_stick->memoria_asignada);
    free(memory_stick);
}