#include "ks_base.h"
#include "ks_conexiones.h"
#include "ks_colas.h"
#include "ks_planificador.h" 
#include "ks_mutex.h"  
#include "ks_proceso.h"    

static void despachar_io_a_dispositivo(char *nombre_dispositivo, uint32_t pid, uint32_t argumento_io, uint32_t argumento_km,char* datos_a_imprimir);
static void avisar_km_destruir_proceso(uint32_t pid);
static int id_cpu_por_socket(int socket);
static void quitar_de_bloqueados_por_fin_de_io(uint32_t pid);
static uint32_t proximo_pid = 1;
static pthread_mutex_t mutex_proximo_pid = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_envio_kernel_memory = PTHREAD_MUTEX_INITIALIZER;

//~~~~~~~~~~~~~~~~ CONTADOR ATOMICO DE PIDS ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//lucas(26/5): cada vez q un proceso ejecuta INIT_PROC necesito un PID nuevo y unico
//arrancamos en 1 porq el 0 ya esta reservado para el proceso inicial
//el mutex es porq dos hilos atender_cliente (uno por cada CPU) podria pedir un PID
//al mismo tiempo, si no lo protejo me dan el mismo numero a los dos y queda el quilombo
static uint32_t obtener_proximo_pid(void){
    pthread_mutex_lock(&mutex_proximo_pid);
    uint32_t pid = proximo_pid++;   //devuelvo el actual y dejo el siguiente listo
    pthread_mutex_unlock(&mutex_proximo_pid);
    return pid;
}
// ---------------------- CONECTAR A KM COMO CLIENTE -----------------------
int conectar_kernel_memory(void){
    char *ip = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char *puerto = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    log_debug(logger, "Conectando con Kernel Memory en %s:%s...", ip, puerto);

    socket_kernel_memory = crear_conexion(ip, puerto);
    enviar_handshake(socket_kernel_memory, HANDSHAKE_KS);
    op_code respuesta = recibir_handshake(socket_kernel_memory);

    if(respuesta == HANDSHAKE_OK){
        log_info(logger, "## Conectado a Kernel Memory");
        //lucas(12/6): apenas cierra el handshake levantamos el hilo lector, igual que hacemos con cada clioete del servidor
        pthread_t hilo_lector_kernel_memory;
        pthread_create(&hilo_lector_kernel_memory, NULL, atender_kernel_memory, NULL);
        pthread_detach(hilo_lector_kernel_memory);
        return 0;}

    log_error(logger, "Handshake fallido con KMemory");
    return -1;
}
//------------------------------------------------------------------------------

void iniciar_servidor_kernel_scheduler(void){
    // levantar el server socket
    char *puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    socket_servidor = iniciar_servidor(puerto_escucha);
    log_debug(logger, "Escuchando en puerto %s...", puerto_escucha);

    // loop infinito aceptando clientes
    while(1){
        int socket_cliente = esperar_cliente(socket_servidor);
        if(socket_cliente == -1)
            continue;

        int *socket_para_hilo = malloc(sizeof(int));
        *socket_para_hilo = socket_cliente;
        
        pthread_t hilo_atencion;
        pthread_create(&hilo_atencion, NULL, thread_atender_cliente, socket_para_hilo);
        pthread_detach(hilo_atencion);
    }
}
// =============== ATENDER CLIENTE COMO SERVIDOR -======================================================

void *thread_atender_cliente(void *arg){
    int socket_cliente = *(int *)arg;
    free(arg);
    atender_cliente(socket_cliente);
    liberar_conexion(socket_cliente);
    return NULL;
}

//~~~~~~~~~~~~~~~~~~~ BUCLE PRINCIPAL DEL KS ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
/* lucas(26(5): atender_cliente() corre en un hilo aparte por cada CPU o IO q se conecta
todo lo q nos mande va a terminar cmabiando el estado de algun proceso. por ejemplo:
si me llega FIN_QUANTUM saco el proceso de exec y lo mando al final de ready otra vez 
*/


/*lucas(26/5): HANDSHAKE inicial, ojo q va ANTES del while
el cliente nos manda HANDSHAKE_CPU o HANDSHAKE_IO UNA sola vez cuando se conecta,
despues nunca mas lo manda, si lo meto dentro del while no se ejecuta nunca porq cada
vuelta del loop quedo esperando un paquete q ya no va a llegar xd
*/
void atender_cliente(int socket_descriptor){
Paquete handshake;
if(!recibir_paquete(socket_descriptor, &handshake)) return;
uint32_t id_cpu_de_este_socket = 0; //lucas(15/6): lo guardo para el desalojo por interrupcion
switch(handshake.operacion){
    case HANDSHAKE_CPU: {
        uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
        log_info(logger, "## CPU %u Conectada", id_cpu);
        registrar_cpu(id_cpu, socket_descriptor); //lucas(26/5): sin esto el planificado no lo "ve"
        break;
    }
    case HANDSHAKE_CPU_INTERRUPCIONES: {
        uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
        id_cpu_de_este_socket = id_cpu; //lucas(15/6): guardo cual CPU es este socket
        registrar_socket_interrupciones(id_cpu, socket_descriptor); //chau warning de id_cpu xd
        break;
    }
    case HANDSHAKE_IO: {
        char *nombre_io = buffer_leer_string(&handshake.payload);
        log_debug(logger, "IO %s Conectada", nombre_io);
        registrar_io(nombre_io, socket_descriptor); //lucas(26/5):para q despachar_io_a_dispositivo lo encuentre despues xd
        free(nombre_io); //lucas(26/5): buffer_leer_string hace malloc, hay q liberar sino leak [a partir de aca lo tomare por sabido y ya no pondre este tipo de comentario asi no lleno de comentarios para cuando haga free por culpa de algun malloc]
        break;
    }
    default:
        log_warning(logger, "Handshake desconocido: %d", handshake.operacion);
        liberar_paquete(&handshake);
        return;
}
liberar_paquete(&handshake);
enviar_handshake(socket_descriptor, HANDSHAKE_OK);
//..........................LOOP DE OPERACIONES ............................................
while(1){
    Paquete paquete;
    if(!recibir_paquete(socket_descriptor, &paquete)) break;

    switch(paquete.operacion){
        //lucas(26/5): la CPU nos confirma q el quantum termino (despues de q nuestro timer le mando FIN_QUANTUM)
        //el proceso vuelve al final de READY a hacer la cola de nuevo
        /*case FIN_QUANTUM: {
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            char *clave_cpu = string_itoa(id_cpu);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu); //lucas(26/5): ojoo string_itoa hizo malloc, hay que liberar
            if(proceso){
            //lucas(27/5): ojo lo q hacemos aca es replanificarlo, si estamos en compactacion (true), el proceso
            //q vuelve NO va a READY normal, va a la lista de desalojados y se hace sem_post, asi el PEDIDO_COMPACTACION
            //se despierta cuando volvieron todas las CPUs    
                if(flag_planificacion_pausada){
                    registrar_cpu_desalojada(proceso); //compactacion en curso: NO va a ready, va a la lista temporal y avisa con sem_post
                } else {
                cambiar_estado_proceso(proceso, ESTADO_READY);
                agregar_a_ready(proceso);
                }
            }
            break;
        }*/
        /*lucas(26/5): el proceso ejecuto un SLEEP/STDIN/STDOUT en su pseudocodigo, lo q hice fue:
        sacarlo de EXEC, mandarlo a BLOCKED y delegar la peticion al IO correspondiente
        (el q tenga el nombre q dice el payload, ej: si dice "STDOUT" busca eñ IO STDOUT)

        igual ojo con el formato del payload, el CPU me lo manda distinto segun q dispositivo sea:

        SLEEP: (id_cpu, pid, "SLEEP", tiempo_ms)
        STDIN: (id_cpu, pid, "STDIN", direccion, tamanio) (evitemos ñ para el quien este leyendon esto xd / de paso quiero ver si realmente leen estos comentarios)
        STDOUT: (id_cpu, pid, "STDOUT", direccion, tamanio)
        
        para el cjeckpoint 2 con el KM mock me alcanza con leer el primer uint32 (q es "arguemtno"), el resto corresponde al check3
        */
        case SYSCALL_IO: {
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            char *dispositivo = buffer_leer_string(&paquete.payload); // STDIN/STDOUT/SLEEP
            uint32_t argumento_io = buffer_leer_uint32(&paquete.payload); // tiempo (SLEEP) o tamaño (STDIN/STDOUT)
            uint32_t argumento_km = buffer_leer_uint32(&paquete.payload); // ignorado (SLEEP) o dirección física (STDIN/STDOUT)

            log_info(logger, "## (%u) - Solicitó syscall: IO", pid);

            char *clave_cpu = string_itoa(id_cpu);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu);
            if(proceso == NULL){ 
                log_warning(logger, "SYSCALL_IO pero el pid %u no estaba en EXEC", pid);
                free(dispositivo);
                break;
            }
            cambiar_estado_proceso(proceso, ESTADO_BLOCKED);
            agregar_a_blocked(proceso);
            iniciar_temporizador_suspension(proceso->pid);

            // =========================================================================
            // SOLUCIÓN: Separamos la lógica según el tipo de dispositivo
            // =========================================================================
            if (strcmp(dispositivo, "STDOUT") == 0) {
                
                log_info(logger, "## STDOUT detectado. Solicitando lectura previa a Kernel Memory...");

                // Creamos la petición para Kernel Memory
                Paquete peticion_kmem;
                crear_paquete(&peticion_kmem, OP_LEER_MEMORY_STICK); // Opcode que maneja KM
                
                buffer_agregar_uint32(&peticion_kmem.payload, proceso->pid);
                buffer_agregar_uint32(&peticion_kmem.payload, argumento_km); // Dirección Física
                buffer_agregar_uint32(&peticion_kmem.payload, argumento_io); // Tamaño a leer
                
                // NOTA: Reemplazar 'socket_kernel_memory' por el nombre de tu variable global del socket de KM
                enviar_paquete(socket_kernel_memory, &peticion_kmem); 
                liberar_paquete(&peticion_kmem);

                // IMPORTANTE: Acá NO llamamos a despachar_io_a_dispositivo.
                // Esperamos a que KM responda en el hilo "atender_kernel_memory".

            } else {
                // Para STDIN y SLEEP, el comportamiento sigue igual que antes.
                // Como no imprimen texto, les pasamos NULL al final de manera segura.
                despachar_io_a_dispositivo(dispositivo, proceso->pid, argumento_io, argumento_km, NULL);
            }
            // =========================================================================

            free(dispositivo);
            break;
        }
        /*case SYSCALL_IO: {
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            char *dispositivo = buffer_leer_string(&paquete.payload); //lucas(26/5): STDIN/STDOUT/SLEEP
            // Marcos(15/7): Argumento que le pasamos a IO
            uint32_t argumento_io = buffer_leer_uint32(&paquete.payload); // tiempo (SLEEP) o tamaño (STDIN/STDOUT)
            // Marcos(15/7): Argumento que le pasamos a Kernel Memory
            uint32_t argumento_km = buffer_leer_uint32(&paquete.payload); // ignorado (SLEEP) o dirección física (STDIN/STDOUT)

            log_info(logger, "## (%u) - Solicitó syscall: IO", pid);

            char *clave_cpu = string_itoa(id_cpu);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu);
            if(proceso == NULL){ //para el debug en si xd
                log_warning(logger, "SYSCALL_IO pero el pid %u no estaba en EXEC", pid);
                free(dispositivo);
                break;
            }
            cambiar_estado_proceso(proceso, ESTADO_BLOCKED);
            agregar_a_blocked(proceso);
            iniciar_temporizador_suspension(proceso->pid);

            // Marcos(15/7): argumento_km se necesita recién al recibir
            // IO_STDIN_FINALIZADA del dispositivo. Para no tener que guardar los
            // datos voy a hacer un "pasamanos" con IO y él me lo dará cuando lo
            // necesite
            //
            despachar_io_a_dispositivo(dispositivo, proceso->pid, argumento_io, argumento_km, datos_a_imprimir); //lucas(26/5): busca añ IO conectado con ese nombre y le manda la peticion

            free(dispositivo);
            break;
        } */
        case SYSCALL_MUTEX_CREATE: {
            uint32_t id_cpu =buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            char *nombre_mutex = buffer_leer_string(&paquete.payload);
            (void)id_cpu; //lucas(26/5): a todos los que casteo a vacio "(void)etc..." es para que me deje de tirar warning por no usarla xd

            log_info(logger, "## (%u) - Solicitó syscall: MUTEX_CREATE", pid);

            mutex_init(nombre_mutex);
            free(nombre_mutex);
            continuar_proceso_en_cpu(id_cpu, pid); //lucas(16/6):sigue en EXEC, le devuelvo el pid
            break;
        }
        case SYSCALL_MUTEX_LOCK: {
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            char *nombre_mutex = buffer_leer_string(&paquete.payload);
            (void) pid; //el pid lo sacamos del proceso_en_exec, no del payload

            log_info(logger, "## (%u) - Solicitó syscall: MUTEX_LOCK", pid);

            t_proceso *proceso = proceso_en_exec(id_cpu);
            if(proceso == NULL){ //lucas: si no estaba en EXEC no sigo
                log_warning(logger, "MUTEX_LOCK pero el pid %u no estaba en EXEC", pid);
                free(nombre_mutex);
                break;
            }
            if(!mutex_lock(nombre_mutex, proceso)){
                //lucas(26/5): si fue false, el mutex estaba TOMADO, mutex_lock ya encolo al proceso en mutex.expera
                //nosotros lo sacamos de EXEC y lo pasamos  BLOCKED, cuando el dueño haga UNLOCK,
                //mutex_unlock nos devuelve este proceso (case UNLOCK q seria el q esta abajo de este case) y lo movemos a READY
                char *clave_cpu = string_itoa(id_cpu);
                sacar_de_exec(clave_cpu);
                free(clave_cpu);
                cambiar_estado_proceso(proceso, ESTADO_BLOCKED);
                agregar_a_blocked(proceso);
                iniciar_temporizador_suspension(proceso->pid);
            } else {
                continuar_proceso_en_cpu(id_cpu, proceso->pid);
            }
            // si fue true: mutex_lock le entrego el mutex al toque, el proceso sigue ejecutando, no hay q hacer nada xd
            free(nombre_mutex);
            break;
        }
        case SYSCALL_MUTEX_UNLOCK: {
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            char *nombre_mutex = buffer_leer_string(&paquete.payload);
            (void)id_cpu; //UNLOCK no bloquea ni desaloja al q libera, solo despierta a otro
            log_info(logger, "## (%u) - Solicitó syscall: MUTEX_UNLOCK", pid);

            t_proceso *despertado = mutex_unlock(nombre_mutex, pid);
            if(despertado){
                if(sacar_de_blocked_por_pid(despertado->pid) != NULL){
                //lucas(26/5): habiia alguien esperando, el primero de la cola  FIFO recbe el mutex y vuelve a READY
                cambiar_estado_proceso(despertado, ESTADO_READY);
                agregar_a_ready(despertado);
                evaluar_desalojo_por_prioridad(despertado);
                } else{
                    //lucas(13/6):no estaba en blocked --> el timer ya lo suspendio mientras esperaba el
                    //mutex va a SUSP READY, NO a READY directo
                    t_proceso *suspendido = sacar_de_susp_blocked_por_pid(despertado->pid);
                    if(suspendido != NULL){
                        cambiar_estado_proceso(suspendido, ESTADO_SUSP_READY);
                        agregar_a_susp_ready(suspendido);
                    }
                }
                
            }
            //si era NULL, nadie esperaba entonces, el mutex queda libre y nadie cambia de estado
            free(nombre_mutex);
            continuar_proceso_en_cpu(id_cpu, pid); //lucas(16/6):el q hizo UNLOCK sigue en EXEC, le devuelvo el pid
            break;
        }
        //lucas(26/5): el proceso termino, va a EXIT con motivo SUCCESS y le avisamos a KM q libere los segmentos (coff Pablo)
        case SYSCALL_EXIT: {
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);

            log_info(logger, "## (%u) - Solicitó syscall: EXIT", pid);
            //lucas(26/5):misma logica q SYSCALL_IO
            char *clave_cpu = string_itoa(id_cpu);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu);
            if(proceso == NULL){ //ando probando los logs en si
                log_warning(logger, "SYSCALL_EXIT pero el proceso %u no esta en EXEC (probable doble syscall de la CPU)", pid);
                break;
            }
            cambiar_estado_proceso(proceso, ESTADO_EXIT);
            log_info(logger, "## (%u) finalizó su ejecucion con motivo de SUCCESS", proceso->pid);
            avisar_km_destruir_proceso(pid);
            destruir_proceso(proceso);
            break;
        }
        /*lucas(4/6): la logica es la misma q los otros: leer payload, mandar a KM
        La diferencia es q aca NO desalojo al proceso (no se bloquea), simplemente le delego el
        laburo a KM y el proceso sigue ejecutando. Si KM no tiene espacio contiguo, dispara
        PEDIDO_COMPACTACION q llega como otro paquete y ahi SII se delojan los CPUs*/
        //lucas(15/6): una vez finalizada "vuelven a enviar el mismo proceso a la CPU que realizo la llamada"
        case SYSCALL_MEM_ALLOC: {
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            uint32_t id_segmento = buffer_leer_uint32(&paquete.payload);
            uint32_t tamanio = buffer_leer_uint32(&paquete.payload);

            log_info(logger, "## (%u) - Solicitó syscall: MEM_ALLOC", pid);
            //lucas(15/6): saco de EXEC y guardo el id_cpu_origen en el PCB para la vuelta
            char *clave_cpu = string_itoa(id_cpu);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu);
            if(proceso == NULL){
                log_warning(logger, "SYSCALL_MEM_ALLOC del pid %u pero no estaba en exec", pid);
                break;
            }
            proceso->id_cpu_origen = (int32_t)id_cpu; //lucas(15/6):para la vuelta en RESPUESTA_SEGMENTO
            t_cpu_info *cpu_info = cpu_info_por_id((int)id_cpu);
            if (cpu_info != NULL) {
                cpu_info->esperando_memoria = true;
            }
            cambiar_estado_proceso(proceso, ESTADO_BLOCKED);
            agregar_a_blocked(proceso);
            /*lucas(4/6): le delego al KM q cree el segmento, KM elige BEST o WORST por lo que vi segun
            ALLOCATION_STRATEGY del config, si no hay hueco contiguo y la suma alcanza, me manda 
            PEDIDO_COMPACTACION y reintenta despues xd*/
            Paquete pedido;
            crear_paquete(&pedido, CREAR_SEGMENTO);
            buffer_agregar_uint32(&pedido.payload, pid);
            buffer_agregar_uint32(&pedido.payload, id_segmento);
            buffer_agregar_uint32(&pedido.payload, tamanio);
            enviar_a_kernel_memory(&pedido);
            liberar_paquete(&pedido);
            break;
        }
        case SYSCALL_MEM_FREE: {
            //lucas(15/6):mismo patron q ALLOC: saco de EXEC, guardo id_cpu, mando a BLOCKED, delego al KM
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            uint32_t id_segmento = buffer_leer_uint32(&paquete.payload);

            log_info(logger, "## (%u) - Solicitó syscall: MEM_FREE", pid);
            char *clave_cpu = string_itoa(id_cpu);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu);
            if(proceso == NULL){
                log_warning(logger, "FREE sin proceso en exec - pid %u", pid); 
                break; }
            proceso->id_cpu_origen = (int32_t)id_cpu;
            t_cpu_info *cpu_info = cpu_info_por_id((int)id_cpu);
            if (cpu_info != NULL) {
                cpu_info->esperando_memoria = true;
            }
            cambiar_estado_proceso(proceso, ESTADO_BLOCKED);
            agregar_a_blocked(proceso);
            //le delego al KM q elimine el segmento
            Paquete pedido;
            crear_paquete(&pedido, ELIMINAR_SEGMENTO);
            buffer_agregar_uint32(&pedido.payload, pid);
            buffer_agregar_uint32(&pedido.payload, id_segmento);
            enviar_a_kernel_memory(&pedido);
            liberar_paquete(&pedido);
            break;
        }
        //lucas(26/5): un IO termino para ese PID --> el proceso vuelve de BLOCKED a READY
        case IO_FINALIZADA: {
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            quitar_de_bloqueados_por_fin_de_io(pid);
            break;
        }
        // Marcos(15/7): tuve que separar el fin de IO para STDIN porque acá hay que pedirle una escritura a KM antes de quitar de bloqueados al proceso
        case IO_STDIN_FINALIZADA: {
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            uint32_t direccion_fisica = buffer_leer_uint32(&paquete.payload);
            uint32_t tamanio = buffer_leer_uint32(&paquete.payload);
            void *datos = malloc(tamanio); buffer_leer(&paquete.payload, datos, tamanio);

            Paquete peticion_escritura = { OP_ESCRIBIR_MEMORY_STICK };
            buffer_agregar_uint32(&peticion_escritura.payload, pid);
            buffer_agregar_uint32(&peticion_escritura.payload, direccion_fisica);
            buffer_agregar_uint32(&peticion_escritura.payload, tamanio);
            // Marcos(15/7) ¿qué pasa si el usuario no ingresó un '\0'? ¿puede pasar eso? en el contexto del TP, creo que no :D
            buffer_agregar_string(&peticion_escritura.payload, datos);
            enviar_a_kernel_memory(&peticion_escritura);
            liberar_paquete(&peticion_escritura);

            free(datos);

            // EXITO_ESCRITURA y ERR_SEG_FAULT se manejan en otro lado

            quitar_de_bloqueados_por_fin_de_io(pid);
            break;
        }


        /*case IO_FINALIZADA: {
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            t_proceso *proceso = sacar_de_blocked_por_pid(pid);
            if(proceso != NULL){
            log_info(logger, "## (%u) finalizó IO y pasa a READY", pid);
            cambiar_estado_proceso(proceso, ESTADO_READY); //emite el log "Pasa del estado..."
            agregar_a_ready(proceso); //al final de la cola otra vez
            evaluar_desalojo_por_prioridad(proceso);
            break;
        }
        //lucas(6/6): si no estaba en BLOCKED, probablemente estaba en SUSP. BLOCKED (timeout disparo)
            proceso = sacar_de_susp_blocked_por_pid(pid);
            if (proceso != NULL) {
             log_info(logger, "## (%u) finalizó IO y pasa a SUSP. READY", pid);
            cambiar_estado_proceso(proceso, ESTADO_SUSP_READY);
            agregar_a_susp_ready(proceso);
            //ojo: NO va a READY directo, espera a q llegue ESPACIO_LIBRE para des-suspender
            break;
        }
        
        //para el debugging, el proceso no esta ni en BLOCKED ni en SUSP. BLOCKED
        log_warning(logger, "IO_FINALIZADA pero el proceso %u no esta en ninguna cola de bloqueados", pid);
         break;
        
         }
        */
        /*lucas(26/5): un proceso pide crear un hijo durante su ejecucion (tipo fork())
        ojo el padre NO se desaloja con esta syscall, sigue ejecutando como si nada
        por aca aca no toque procesos_en_exec ni el timer del quantum a diferencia de IO/MUTEX/EXIT*/

        case SYSCALL_INIT_PROC: {
            //lucas(26/5) ojo: el orden de los campos TIENE q matchear lo q manda la CPU 
            //(id_cpu, pid_padre, path, prioridad), sino se lee todo corrupto
            uint32_t id_cpu = buffer_leer_uint32(&paquete.payload);
            uint32_t pid_padre = buffer_leer_uint32(&paquete.payload);
            char *path_archivo = buffer_leer_string(&paquete.payload);
            uint32_t prioridad_hijo = buffer_leer_uint32(&paquete.payload);
        
            log_info(logger, "## (%u) - Solicitó syscall: INIT_PROC", pid_padre);
            uint32_t nuevo_pid = obtener_proximo_pid(); //obtener_proximo_pid es atomico, no me pisan otros hilos
        
            t_proceso *proceso_hijo = crear_proceso(nuevo_pid, prioridad_hijo);
            proceso_hijo->path_instrucciones = strdup(path_archivo);

            //bloquea hasta que KM confirme (PROCESO_CREADO_OK). Antes se
            // mandaba el paquete y enseguida se hacía agregar_a_new, entonces
            // si el padre hacía EXIT justo después, el hijo llegaba a EXEC y
            // la CPU pedía su instrucción 0 antes de que KM lo tuviera creado.
            bool ok = solicitar_creacion_proceso_a_memoria(proceso_hijo, path_archivo);
            if (!ok) {
                log_error(logger, "KM no pudo crear el proceso %u (INIT_PROC), se descarta", nuevo_pid);
                destruir_proceso(proceso_hijo);
            } else {
                agregar_a_new(proceso_hijo);
                //el planificador de largo plazo lo agarra solo en su proximo ciclo y lo pasa a READY
            }
            //el planificador de largo plazo lo agarra solo en su proximo ciclo y lo pasa a READY
        
            free(path_archivo);
            //lucas(16/6): el padre NO cambia de estado, sigue en EXEC, pero la CPU igual se
            //desalojo (me mando su contexto y me pide el proximo pid), asi q le devuelvo
            //el MISMO pid del padre para q siga ejecutando en la instruccion sig xd
            continuar_proceso_en_cpu(id_cpu, pid_padre);
            break;
        }
        case PEDIDO_DESALOJO_INTERRUPCION: {
            /* marcos(14/6):
             * Check Interrupt
             *
             * En este momento, se deberá chequear si el Kernel Scheduler nos
             * envió una interrupción al PID que se está ejecutando. En caso
             * afirmativo, se actualiza el contexto de ejecución en el Kernel
             * Memory y se le devuelve el PID al Kernel Scheduler con el motivo
             * de la interrupción. Caso contrario, se descarta la interrupción.
             */
            /*Paquete paquete;
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            op_code tipo = buffer_leer_uint32(&paquete.payload);
            liberar_paquete(&paquete);
            log_warning(logger, "TODO: PEDIDO_DESALOJO_INTERRUPCION recibido de CPU (pid=%u, tipo=%i)", pid, tipo);
            break;*/
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            op_code tipo = buffer_leer_uint32(&paquete.payload);
            char *clave_cpu = string_itoa(id_cpu_de_este_socket);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu);
            if(proceso != NULL){
                if(flag_planificacion_pausada){
                    registrar_cpu_desalojada(proceso);
                } else {
                    cambiar_estado_proceso(proceso, ESTADO_READY);
                    agregar_a_ready(proceso); //lucas(15/6): el olanificador le da otro proceso a esta CPU
                }
            }
            log_debug(logger, "(%u) - lo desalojé por interrupción (tipo=%i)", pid, tipo); //lucas(15/6): log para el debug
            break;
        }
        case ERR_SEG_FAULT: {
            // La CPU manda un paquete con el PID del proceso que tuvo un Segmentation Fault, la dirección y el tamaño del acceso inválido.
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            buffer_leer_uint32(&paquete.payload); // dirección
            buffer_leer_uint32(&paquete.payload); // tamaño

            log_info(logger, "## (%u) - Finaliza por Segmentation Fault", pid);

            // Obtener id_cpu a partir del socket actual del hilo
            int id_cpu = id_cpu_por_socket(socket_descriptor);
            if (id_cpu == -1) {
                log_warning(logger, "SEG_FAULT del pid %u pero no se encontro la CPU", pid);
                break;
            }

            char *clave_cpu = string_itoa(id_cpu);
            t_proceso *proceso = sacar_de_exec(clave_cpu);
            free(clave_cpu);

            if (proceso == NULL) {
                log_warning(logger, "SEG_FAULT del pid %u pero no estaba en EXEC", pid);
                break;
            }

            cambiar_estado_proceso(proceso, ESTADO_EXIT);
            log_info(logger, "## (%u) finalizó su ejecucion con motivo de SEG_FAULT", proceso->pid);
            avisar_km_destruir_proceso(pid);
            destruir_proceso(proceso);
            break;
        }
        default:
            log_warning(logger, "Operación %d no manejada", paquete.operacion);
    }
    liberar_paquete(&paquete);
}
}
//.......................... funciones auxiliares ......................
static void despachar_io_a_dispositivo(char *nombre_dispositivo, uint32_t pid, uint32_t argumento_io, uint32_t argumento_km,char* datos_a_imprimir){
    //lucas(26/5): tomamos el lock porq otra CPU puede estar agregando IOs en paralelo
    pthread_mutex_lock(&mutex_ios_conectadas);
    int socket_io = -1;
    for(int i = 0; i < list_size(ios_conectadas); i++){ //se puede mejorar, pero por ahora va xd
        t_io_info *io = list_get(ios_conectadas, i);
        if(strcmp(io->nombre, nombre_dispositivo) == 0){
            socket_io = io->socket_datos;
            break; //si lo encuentra, dejamos de buscar
        }
    }
    pthread_mutex_unlock(&mutex_ios_conectadas);
    //lucas(26/5): peroo si no hay un IO con ese nombre conectado, warning y nos vamos 
    if(socket_io == -1) {
        log_warning(logger, "No hay IO conectado para '%s' (PID %u)", nombre_dispositivo, pid);
        return;
    }

    //lucas(26/5): le mandamos (PID, argumento), el IO sabe q hacer segun su tipo
    Paquete paquete_io;
    crear_paquete(&paquete_io, PETICION_IO);
    buffer_agregar_uint32(&paquete_io.payload, pid);

    if(!strcmp(nombre_dispositivo, "STDIN")) {
        buffer_agregar_uint32(&paquete_io.payload, argumento_io);
        buffer_agregar_uint32(&paquete_io.payload, argumento_km);
    }
    if(!strcmp(nombre_dispositivo, "STDOUT")) {
       // log_error(logger, "OJO: faltan cosas en STDOUT");
        buffer_agregar_string(&paquete_io.payload, datos_a_imprimir); //son datos traidos de Kernel Memory
    }
    if(!strcmp(nombre_dispositivo, "SLEEP")) {
        buffer_agregar_uint32(&paquete_io.payload, argumento_io);
    }

    enviar_paquete(socket_io, &paquete_io);
    liberar_paquete(&paquete_io);
}

static void avisar_km_destruir_proceso(uint32_t pid){
    Paquete paquete_fin;
    crear_paquete(&paquete_fin, FINALIZAR_PROCESO);
    buffer_agregar_uint32(&paquete_fin.payload, pid);
    enviar_a_kernel_memory(&paquete_fin);
    liberar_paquete(&paquete_fin);
}

// Pablo(5/6): dado un socket de CPU, devuelve su id_cpu correspondiente (busca en cpus_conectadas)
static int id_cpu_por_socket(int socket) {
    pthread_mutex_lock(&mutex_cpus_conectadas);
    int id = -1;
    for (int i = 0; i < list_size(cpus_conectadas); i++) {
        t_cpu_info *cpu = list_get(cpus_conectadas, i);
        if (cpu->socket_datos == socket) {
            id = cpu->id_cpu;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_cpus_conectadas);
    return id;
}

// Marcos(15/7): Era la respuesta al recibir IO_FINALIZADA. Lo pasé a una función para separar IO_FINALIZADA de IO_STDIN_FINALIZADA y no repetir código
static void quitar_de_bloqueados_por_fin_de_io(uint32_t pid) {
    t_proceso *proceso = sacar_de_blocked_por_pid(pid);
    if (proceso != NULL) {
        log_info(logger, "## (%u) finalizó IO y pasa a READY", pid);
        cambiar_estado_proceso(proceso, ESTADO_READY);
        agregar_a_ready(proceso);
        evaluar_desalojo_por_prioridad(proceso);
        return;
    }

    proceso = sacar_de_susp_blocked_por_pid(pid);
    if (proceso != NULL) {
        log_info(logger, "## (%u) finalizó IO y pasa a SUSP. READY", pid);
        cambiar_estado_proceso(proceso, ESTADO_SUSP_READY);
        agregar_a_susp_ready(proceso);
        // intentar desuspender ahora que hay un proceso en SUSP_READY
        intentar_desuspender_procesos();
        return;
    }

    log_warning(logger, "IO_FINALIZADA pero el proceso %u no esta en ninguna cola de bloqueados", pid);
}

/*~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
lucas(13/6): contexto, despues del handshake nadie volvia a leer este socket, nosotros nos
conectamos al KM (somos su cleinte), entonces atender_cliente jamas lo atendia
todo lo que el KM nos mandaba moria sin leer xd*/

//mismo patron q el atender_kernel_memory del swap de Pablo, hilo dedicado +switch propio

/*lucas(13/6): viendo, enviar_paquete hace 3 send() separados (op + tamaño + payload), osea qie si
dos hilos escriben al mismo socket a la vez se entrelazan os bytes y el KM lee fruta xd
Por lo que decidi que TODOS los envios al KM pasan por aca (planificador, timers de suspension, syscalls, etc todos)*/
bool enviar_a_kernel_memory(Paquete *paquete){
    pthread_mutex_lock(&mutex_envio_kernel_memory);
    bool se_pudo_enviar = enviar_paquete(socket_kernel_memory, paquete);
    pthread_mutex_unlock(&mutex_envio_kernel_memory);
    return se_pudo_enviar;
}

void *atender_kernel_memory(void *sin_uso){
    while(1){
        Paquete paquete;
        if(!recibir_paquete(socket_kernel_memory, &paquete)){
            log_error(logger, "Se perdió la conexión con Kernel Memory");
            break;
        }
        switch(paquete.operacion){
            //lucas(6/6): KM me avisa q se cayo un MS y la memoria quedo corrupta, hay q matar TODO y cerrar el KS
        case MEMORIA_CORRUPTA: {
            log_warning(logger, "Memoria corrupta detectada -- iniciando BSOD"); //para el debugging

            finalizar_todos_los_procesos_con("BSOD");
            Paquete apagado;
            crear_paquete(&apagado, BSOD);
            enviar_a_kernel_memory(&apagado);
            liberar_paquete(&apagado);
            //el TP dice q el KS se cierra despues de BSOD,no q sigue ejecutando
            log_debug(logger, "Kernel Scheduler finalizando por BSOD");
            exit(EXIT_FAILURE);
        }
        //lucas(27/5): KM me pide desalojar todas las CPUs antes de compactar
        case PEDIDO_COMPACTACION: {

            log_info(logger, "## Inicio de compactación");
            flag_planificacion_pausada = true; //lucas(27/5): para evitar el race condition, la idea es que avise al planificador q pause (no evnia mas PIDs hasta fin de compactacion)
            desalojar_todas_las_cpus(); //lucas(27/5): recordatorio de mandar INTERRUPCION a cada CPU registrada en cpus_conectadas

            //lucas(27/5): mi idea es que bloquea hasta q todas las CPUs hayan vuelto sus PIDs
            //lo armo con un semaforo contador (sem_t), detalles en ks_planificador.c xd
            esperar_que_se_desalojen_todas();

            Paquete ok; //lucas(25/5): OK, KM ya puede compactar
            crear_paquete(&ok, FIN_COMPACTACION);
            enviar_a_kernel_memory(&ok);
            liberar_paquete(&ok);
            break;
        }
             //lucas(6/6): KM me avisa q se libero memoria --> intentar des-suspender procesos en cola_susp_ready
        case ESPACIO_LIBRE: {
             uint32_t espacio_disponible = buffer_leer_uint32(&paquete.payload);
             log_debug(logger, "Recibido ESPACIO_LIBRE de KM (%u bytes disponibles), intentando des-suspender", espacio_disponible);
             (void)espacio_disponible;   //por ahora no lo uso para decidir, lo logueo nomas
             intentar_desuspender_procesos();
            break;
        }
        case FIN_COMPACTACION: {
            //lucas(27/5): KM termino de compactar, los procesos q habiamos desalojados vuelven a READY
            log_info(logger, "## Fin de compactación");

            flag_planificacion_pausada = false;
            //lucas(27/5): los procesos desalojados se ponen al principio de READY segun el TP
            replanificar_procesos_desalojados();
            break;
        }
        case PROCESO_CREADO_OK: {
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            uint32_t resultado = buffer_leer_uint32(&paquete.payload); // 0 = ok, 1 = fallo

            t_proceso *proceso = sacar_de_pendientes_creacion_km_por_pid(pid);
            if (proceso == NULL) {
                log_warning(logger, "PROCESO_CREADO_OK de pid %u pero no estaba en pendientes de creacion", pid);
                break;
            }
            proceso->creado_en_km_ok = (resultado == 0);
            sem_post(&proceso->sem_creado_en_km); //destraba el sem_wait de solicitar_creacion_proceso_a_memoria
            break;
        }
        case RESPUESTA_SEGMENTO: {
            uint32_t resultado = buffer_leer_uint32(&paquete.payload);
            uint32_t pid = buffer_leer_uint32(&paquete.payload);

            // Buscar sin sacar — puede que no haya llegado a blocked todavia
            t_proceso *proceso = buscar_en_blocked_por_pid(pid);
            if (proceso == NULL) {
                for (int i = 0; i < 10 && proceso == NULL; i++) {
                    usleep(5000);
                    proceso = buscar_en_blocked_por_pid(pid);
                }
            }
            if (proceso == NULL) {
                log_warning(logger, "RESPUESTA_SEGMENTO de pid %u pero no esta en BLOCKED", pid);
                break;
            }

            // Garantizar que agregar_a_blocked termino completamente
            sem_wait(&proceso->sem_en_blocked);

            proceso = sacar_de_blocked_por_pid(pid);
            if (proceso == NULL) {
                log_warning(logger, "RESPUESTA_SEGMENTO: pid %u desaparecio de blocked", pid);
                break;
            }

            int32_t id_cpu_destino = proceso->id_cpu_origen;
            proceso->id_cpu_origen = -1;

            t_cpu_info *cpu = cpu_info_por_id(id_cpu_destino);

            if (resultado == 0) {
                // Verificar si la CPU destino sigue disponible
                if (cpu != NULL && cpu_esta_libre(id_cpu_destino)) {
                    // CPU libre — mandar el proceso directamente
                    asignar_proceso_a_cpu(id_cpu_destino, proceso);
                    cpu->esperando_memoria = false; // Reset ONLY AFTER assigning to exec
                    Paquete envio;
                    crear_paquete(&envio, DEVOLVER_PID);
                    buffer_agregar_uint32(&envio.payload, proceso->pid);
                    enviar_paquete(cpu->socket_datos, &envio);
                    liberar_paquete(&envio);
                    log_debug(logger, "el KM creó el segmento - pid %u, lo reenvió a la cpu %d",
                            pid, id_cpu_destino);
                } else {
                    // CPU ocupada (fue desalojada por quantum mientras esperaba)
                    // Mandar el proceso a READY para que el planificador lo reencole
                    if (cpu != NULL) {
                        cpu->esperando_memoria = false;
                    }
                    log_debug(logger, "el KM creó el segmento - pid %u, CPU %d ocupada, va a READY",
                            pid, id_cpu_destino);
                    cambiar_estado_proceso(proceso, ESTADO_READY);
                    agregar_a_ready(proceso);
                }
            } else {
                if (cpu != NULL) {
                    cpu->esperando_memoria = false;
                }
                log_warning(logger, "el KM no pudo crear el segmento - pid %u (resultado %u)",
                            pid, resultado);
                cambiar_estado_proceso(proceso, ESTADO_EXIT);
                avisar_km_destruir_proceso(pid);
                destruir_proceso(proceso);
            }
            break;
        }
        case EXITO_ESCRITURA:
            log_debug(logger, "EXITO_ESCRITURA recibido de KM");
            break;
        case EXITO_LECTURA: {
            // Leemos en el mismo orden exacto en que empaqueta KM
            uint32_t pid = buffer_leer_uint32(&paquete.payload);
            uint32_t tamanio = buffer_leer_uint32(&paquete.payload);
            char* datos_leidos = buffer_leer_string(&paquete.payload);

            log_info(logger, "## KMem leyó con éxito el texto para el PID %u. Despachando a STDOUT...", pid);

            // Ahora sí llamamos a despachar pasándole el string real
            despachar_io_a_dispositivo("STDOUT", pid, 0, 0, datos_leidos);

            free(datos_leidos);
            break;
        }
        default:
            log_warning(logger, "Operación desconocida del KM %d", paquete.operacion);
        }
        liberar_paquete(&paquete);
    }
    return NULL;
}
