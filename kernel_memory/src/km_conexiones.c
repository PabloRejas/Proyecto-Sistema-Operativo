#include "km_base.h"

static void manejar_solicitud_alloc(int socket_cliente, Paquete* paquete);
static void manejar_lectura(int socket_cliente, Paquete* paquete);
static void manejar_escritura(int socket_cliente, Paquete* paquete);

//guardo el socket del kernel scheduler para poder avisarle luego que se dispone de mas memoria 
int socket_kernel_scheduler = -1;
int socket_swap = -1;

uint32_t puerto_escucha_memory_stick_siguiente;
// Debe sincronizarse porque hay varios hilos atendiendo clientes y puede darse un race condition
static uint32_t nuevo_puerto_para_memory_stick() {
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&mutex);
    uint32_t puerto = puerto_escucha_memory_stick_siguiente++;
    pthread_mutex_unlock(&mutex);
    return puerto;
}
// Maneja la desconexión de un Memory Stick y notifica al Kernel Scheduler si es necesario y de paso lo desacoplo extrayendo lògica
void manejar_desconexion_memory_stick(int socket_ms) {
    desregistrar_memory_stick(socket_ms);
    if (socket_kernel_scheduler != -1) {
        log_error(logger, "## Memoria corrupta — avisando al Kernel Scheduler");
        Paquete aviso;
        aviso.operacion = MEMORIA_CORRUPTA;
        crear_buffer(&aviso.payload);
        enviar_paquete(socket_kernel_scheduler, &aviso);
        destruir_buffer(&aviso.payload);
    } else {
        log_error(logger, "## Memoria corrupta pero KS no conectado");
    }
}
bool atender_cliente(t_socket_e_ip cliente) {

    bool es_memory_stick = false; //es una variable q indica si el cliente que se conectó es un Memory Stick, para saber si tengo que avisar al KS en caso de desconexión
    Paquete handshake;

    if (!recibir_paquete(cliente.socket, &handshake)) {
        liberar_conexion(cliente.socket);
        return false;
    }
    switch (handshake.operacion) {
        case HANDSHAKE_CPU: {
            uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
            log_info(logger, "## CPU %d Conectada", id_cpu);

            uint32_t seg_max_size = tamanio_maximo_segmento;

            Paquete respuesta;
            respuesta.operacion = HANDSHAKE_OK;
            crear_buffer(&respuesta.payload); // ← ¡Obligatorio inicializar!
            buffer_agregar_uint32(&respuesta.payload, seg_max_size);
            
            enviar_paquete(cliente.socket, &respuesta);
            destruir_buffer(&respuesta.payload); // ← Cambiar liberar_paquete por destruir_buffer si no usaron crear_paquete
            break;
        }
        /*
        
        case HANDSHAKE_CPU: {
            uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
            log_info(logger, "## CPU %d Conectada", id_cpu);

            uint32_t seg_max_size = tamanio_maximo_segmento;

            // Enviarle a CPU el seg_max_size
            Paquete respuesta = { .operacion = HANDSHAKE_OK };
            buffer_agregar_uint32(&respuesta.payload, seg_max_size);
            enviar_paquete(cliente.socket, &respuesta);
            liberar_paquete(&respuesta);
            break;
        }*/
        case HANDSHAKE_KS:
            socket_kernel_scheduler = cliente.socket;
           log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", socket_kernel_scheduler);

            enviar_handshake(cliente.socket,HANDSHAKE_OK);
            break;
        case HANDSHAKE_MS:
            es_memory_stick = true; 
            //recibo la memoria del Memory Stick que se conectò
            uint32_t tamanio = buffer_leer_uint32(&handshake.payload);
            char *puerto_escucha = NULL;

            // marcos(18/6): ALGORITMO DE ASIGNACIÓN DE PUERTOS PARA LOS MEMORY STICK:
            //
            // MS debe elegir un puerto de escucha libre para que CPU se conecte a él.
            // Si cada MS tiene un puerto distinto, las CPUs pueden elegir al MS en específico que necesitan para pedirle información,
            // cosa que no pasa si todos los puertos son iguales (porque se conectaría a uno random del conjunto).
            while (1) {
                Paquete respuesta = { HANDSHAKE_OK };
                // marcos: un truco sucio :p (para poder reutilizar el buffer al cambiar el puerto)
                uint32_t puerto = nuevo_puerto_para_memory_stick();
                respuesta.payload.stream = &puerto;
                respuesta.payload.size = sizeof(puerto);
                enviar_paquete(cliente.socket, &respuesta);

                // Validar que el MS pudo bind()'ear el socket en ese puerto de escucha.
                // Si no pudo, le asignamos otro número hasta que pueda
                Paquete validacion;
                recibir_paquete(cliente.socket, &validacion);
                // El payload no se usa y hay que evitar memory leaks
                destruir_buffer(&validacion.payload);

                if (validacion.operacion == HANDSHAKE_MS_PUERTO_OK) {
                    puerto_escucha = string_from_format("%u", puerto);
                    break;
                }
                if (validacion.operacion != HANDSHAKE_MS_PUERTO_ERROR) {
                    log_warning(logger,
                            "Se esperaba la respuesta de MS pero se recibió el código %i",
                            validacion.operacion);
                    break;
                }
            }

            //Ahora que tengo su memoria y su socket puedo registrarlo en la maldita lista del maldito proceso
            registrar_memory_stick(cliente.socket, tamanio, cliente.ip, puerto_escucha);
            free(puerto_escucha);
            
            if (socket_kernel_scheduler != -1) {
                //aviso al Kernel Scheduler que se dispone de mas memoria, enviandole el tamaño total de memoria principal/fisica
                avisar_tamanio_total(socket_kernel_scheduler);
            } else {
                log_warning(logger, "## KS no conectado aun, se avisara cuando se conecte");
            }
            liberar_paquete(&handshake);
            return false;

        case HANDSHAKE_SWAP:
            tamanio_bloque     = buffer_leer_uint32(&handshake.payload);
            tamanio_swap_total = buffer_leer_uint32(&handshake.payload);
            socket_swap        = cliente.socket;

            // Inicializo el bitmap de swap
            uint32_t cantidad_bloques = tamanio_swap_total / tamanio_bloque;
            uint32_t bytes_bitmap = (cantidad_bloques + 7) / 8; // +7 para redondear hacia arriba, /8 porque cada byte tiene 8 bits

            pthread_mutex_lock(&mutex_bitmap_swap);
            if (bitmap_swap != NULL) bitarray_destroy(bitmap_swap);

            // Reservar el buffer de chars y pasarselo al bitarray
            char* buffer_bitmap = calloc(bytes_bitmap, sizeof(char)); // calloc para inicializar en 0
            bitmap_swap = bitarray_create_with_mode(buffer_bitmap,bytes_bitmap,LSB_FIRST); 
            pthread_mutex_unlock(&mutex_bitmap_swap);

            log_info(logger, "SWAP Conectado -- Tamaño de bloque: %u - Tamaño total: %u - Bloques: %u",
                    tamanio_bloque, tamanio_swap_total, cantidad_bloques);
            enviar_handshake(cliente.socket,HANDSHAKE_OK);
            
             liberar_paquete(&handshake);   
             return false; 
        default:
            log_warning(logger, "Handshake desconocido: %d", handshake.operacion);
            liberar_paquete(&handshake);
            liberar_conexion(cliente.socket);
            return false;
    }
    liberar_paquete(&handshake);

    while (1) {
        Paquete recibido;
        bool ok = recibir_paquete(cliente.socket, &recibido);
        if (!ok) {
            if (es_memory_stick) manejar_desconexion_memory_stick(cliente.socket);
            break;
        }

        if (recibido.operacion == CLIENTE_DESCONECTADO) {
            liberar_paquete(&recibido);
            break;
        }
        //log_info(logger, "Operación recibida: %d", recibido.operacion);

    //Segun la operacion recibida, se llama a la funcion correspondiente
        switch (recibido.operacion) {
                
            case SOLICITAR_CONTEXTO:
                //Envio el contexto de ejecucion del proceso solicitado por la CPU
                enviar_contexto(cliente.socket, &recibido);
                break;
             case SOLICITAR_INSTRUCCION:
               
                //recibo el pid y el pc de la instruccion solicitada
                enviar_instruccion(cliente.socket, &recibido);
               
                //uint32_t pid, pc;
               //char* instruccion_Solicitada = obtener_instruccion(uint32_t pid, pc);
                break;
            case ENVIAR_CONTEXTO:
                //recibo el contexto de ejecucion actualizado del proceso enviado por la CPU y actualizo el contexto del proceso en el diccionario de procesos del Kernel Memory
                actualizar_contexto(&recibido);
                break;
            
            //esto bueno, sera algo asi KS-MS-IO
            case OP_ESCRIBIR_MEMORY_STICK:

                manejar_escritura(cliente.socket, &recibido);
                break;

            case OP_LEER_MEMORY_STICK:

                manejar_lectura(cliente.socket, &recibido);
                break;
             
                
             case CREAR_PROCESO: {
                uint32_t pid = buffer_leer_uint32(&recibido.payload);
                char* path = buffer_leer_string(&recibido.payload);
                t_proceso* proceso_creado = crear_proceso(pid, path);
                free(path); // ←[muy sus esa flecha perfecta xd "<--"] obligatorio, buffer_leer_string hace malloc

                // aviso al KS si pude o no crear el proceso, asi NO lo manda a
                // READY/EXEC antes de que yo termine de registrarlo
                // el KS a veces mandaba
                // la primera instrucción del hijo antes de que yo lo tuviera
                // en el diccionario -> "PID no encontrado")
                Paquete respuesta;
                crear_paquete(&respuesta, PROCESO_CREADO_OK);
                buffer_agregar_uint32(&respuesta.payload, pid);
                buffer_agregar_uint32(&respuesta.payload, proceso_creado != NULL ? 0 : 1);
                enviar_paquete(cliente.socket, &respuesta);
                liberar_paquete(&respuesta);
                break;
            }   
            /*case CREAR_PROCESO: {
                uint32_t pid = buffer_leer_uint32(&recibido.payload);
                char* path = buffer_leer_string(&recibido.payload);
                crear_proceso(pid, path);
                free(path); // ←[muy sus esa flecha perfecta xd "<--"] obligatorio, buffer_leer_string hace malloc
                break;
            }
            */
            case SUSPENDER_PROCESO: {
                uint32_t pid = buffer_leer_uint32(&recibido.payload);
                suspender_proceso(pid);
                break;
            }

            case DESUSPENDER_PROCESO: {
                uint32_t pid = buffer_leer_uint32(&recibido.payload);
                desuspender_proceso(pid);
                break;
            }
            
            case FINALIZAR_PROCESO: {
                uint32_t pid = buffer_leer_uint32(&recibido.payload);
                // elimina del diccionario y libera huecos de todos sus segmentos
                finalizar_proceso(pid);
                break;
            }
            case CREAR_SEGMENTO: { //lucas(15/6): KS nunca lo recibia y por eso siempre me caia en default en los test

                manejar_solicitud_alloc(cliente.socket, &recibido);
                break;
            } 
            case ELIMINAR_SEGMENTO: { //lucas(15/6): KS nunca lo recibia y por eso siempre me caia en default en los test
                uint32_t pid = buffer_leer_uint32(&recibido.payload);
                uint32_t id_segmento = buffer_leer_uint32(&recibido.payload);
                bool ok = eliminar_segmento(pid, id_segmento);
                uint32_t resultado = 0; //lucas(15/6): 0 = ok (es lo q espera el KS)
                if(!ok) resultado = 1;//si fallo, 1 = error
                Paquete respuesta;
                respuesta.operacion = RESPUESTA_SEGMENTO;//lucas(15/6)mismo opcode q el alloc, asi el KS re-despacha igual xd
                crear_buffer(&respuesta.payload);
                buffer_agregar_uint32(&respuesta.payload, resultado);
                buffer_agregar_uint32(&respuesta.payload, pid);
                enviar_paquete(cliente.socket, &respuesta);
                destruir_buffer(&respuesta.payload);
                break;
            }                       
            
            case BSOD:
                log_error(logger, "## BSOD recibido desde KS");
                avisar_bsod_a_modulos();
                raise(SIGINT);
                break;

            case LISTAR_MEMORY_STICKS: {
                pthread_mutex_lock(&mutex_memoria);
                uint32_t cantidad = list_size(memory_sticks);
                Paquete respuesta;
                respuesta.operacion = LISTAR_MEMORY_STICKS;
                crear_buffer(&respuesta.payload);
                buffer_agregar_uint32(&respuesta.payload, cantidad);
                for (int i = 0; i < cantidad; i++) {
                    t_memory_stick* stick = list_get(memory_sticks, i);
                    buffer_agregar_uint32(&respuesta.payload, stick->base_global);
                    buffer_agregar_uint32(&respuesta.payload, stick->tamanio);
                    buffer_agregar_uint32(&respuesta.payload, stick->ip);
                    buffer_agregar_string(&respuesta.payload, stick->puerto_escucha);
                }
                pthread_mutex_unlock(&mutex_memoria);
                enviar_paquete(cliente.socket, &respuesta);
                destruir_buffer(&respuesta.payload);
                break;
            }

                     

                default:
                    log_warning(logger, "Operación desconocida: %d", recibido.operacion);
                    break;
        }
        liberar_paquete(&recibido);
                
    }
    return true;
}


void* thread_atender_cliente(void *arg) {
    t_socket_e_ip cliente = *(t_socket_e_ip*)arg;
    free(arg);
    bool corresponde_cerrar = atender_cliente(cliente);
    if (corresponde_cerrar) {
        liberar_conexion(cliente.socket);
    }
    return NULL;
}

/**
 * 
 */
static void manejar_solicitud_alloc(int socket_cliente, Paquete* paquete){
    uint32_t pid = buffer_leer_uint32(&paquete->payload);
    uint32_t id_segmento = buffer_leer_uint32(&paquete->payload);
    uint32_t tamanio = buffer_leer_uint32(&paquete->payload);

    log_info(logger, "## PID %u - Solicitud MEM_ALLOC - ID Segmento: %u - Tamaño: %u", pid, id_segmento, tamanio);


    t_alloc_result resultado = crear_segmento(pid, id_segmento, tamanio);

    // Bucle de compactacion
    if(resultado == ALLOC_NEED_COMPACTION){
        if(socket_kernel_scheduler == -1){
            log_error(logger, "## Error: No se puede compactar porque el Kernel Scheduler no está conectado");
            enviar_codigo(socket_cliente, ALLOC_NOT_OK);
            return;
        }

        // Notificar scheduler la necesidad de compactar
        Paquete peticion_compactacion;
        peticion_compactacion.operacion = PEDIDO_COMPACTACION; //lucas(15/6): KS nunca lo recibia y por eso siempre me caia en default en los test
        crear_buffer(&peticion_compactacion.payload);
        enviar_paquete(socket_kernel_scheduler, &peticion_compactacion);
        destruir_buffer(&peticion_compactacion.payload);

        // Esperar confirmacion de desalojo de CPUs
        Paquete confirmacion;
        esperar_paquete(&confirmacion, FIN_COMPACTACION, socket_kernel_scheduler);
        liberar_paquete(&confirmacion);

        // Ejecutar la compactacion
        realizar_compactacion();

        // Notificar al scheduler que finalizamos la compactacion
        Paquete fin_compactacion;
        fin_compactacion.operacion = FIN_COMPACTACION;
        crear_buffer(&fin_compactacion.payload);
        enviar_paquete(socket_kernel_scheduler, &fin_compactacion);
        destruir_buffer(&fin_compactacion.payload);

        // Reintentar la asignacion del segmento (Deberia dar ALLOC_OK)
        resultado = crear_segmento(pid, id_segmento, tamanio);
    }

    // Responder el resultado
    Paquete respuesta;
    //respuesta.operacion = resultado == ALLOC_OK ? ALLOC_OK : ALLOC_NOT_OK;
    respuesta.operacion = RESPUESTA_SEGMENTO;
    crear_buffer(&respuesta.payload);
    buffer_agregar_uint32(&respuesta.payload, resultado);
    buffer_agregar_uint32(&respuesta.payload, pid);
    enviar_paquete(socket_cliente, &respuesta);
    destruir_buffer(&respuesta.payload);

}

static void manejar_lectura(int socket_cliente, Paquete* paquete){
    uint32_t pid = buffer_leer_uint32(&paquete->payload);
    uint32_t direccion_logica = buffer_leer_uint32(&paquete->payload);
    uint32_t tamanio = buffer_leer_uint32(&paquete->payload);

    bool seg_fault = false;
    void* datos_leidos = leer_memoria(pid, direccion_logica, tamanio, &seg_fault);

    Paquete respuesta;
    respuesta.operacion = seg_fault ? ERR_SEG_FAULT : EXITO_LECTURA;
    crear_buffer(&respuesta.payload);
    if(seg_fault){
        log_error(logger, "## PID %u - SEGFAULT en lectura de memoria. Dir. Lógica: %u - Tamaño: %u", pid, direccion_logica, tamanio);
        buffer_agregar_uint32(&respuesta.payload, 0); // No se leen bytes
    } else {
        buffer_agregar_uint32(&respuesta.payload, pid);           // 1. Mandamos el PID
        buffer_agregar_uint32(&respuesta.payload, tamanio);       // 2. Mandamos el tamaño
        buffer_agregar_string(&respuesta.payload, (char*)datos_leidos); // 3. ¡Mandamos la data real!
    }
    enviar_paquete(socket_cliente, &respuesta);
    destruir_buffer(&respuesta.payload);
    free(datos_leidos);
}

static void manejar_escritura(int socket_cliente, Paquete* paquete){
    uint32_t pid = buffer_leer_uint32(&paquete->payload);
    uint32_t direccion_logica = buffer_leer_uint32(&paquete->payload);
    uint32_t tamanio = buffer_leer_uint32(&paquete->payload);
    void* datos_a_escribir = buffer_leer_string(&paquete->payload);

    bool exito = escribir_memoria(pid, direccion_logica, datos_a_escribir, tamanio);
    free(datos_a_escribir);
    
    Paquete respuesta;
    crear_buffer(&respuesta.payload);
    
    respuesta.operacion = exito ? EXITO_ESCRITURA : ERR_SEG_FAULT;
    
    enviar_paquete(socket_cliente, &respuesta);
    destruir_buffer(&respuesta.payload);
}

void avisar_bsod_a_modulos(void) {
    log_info(logger, "## Avisando BSOD a todos los modulos...");

    pthread_mutex_lock(&mutex_memoria);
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
    pthread_mutex_unlock(&mutex_memoria);

    if (socket_swap != -1) {
        Paquete aviso;
        aviso.operacion = BSOD;
        crear_buffer(&aviso.payload);
        enviar_paquete(socket_swap, &aviso);
        destruir_buffer(&aviso.payload);
    }
}

pthread_mutex_t mutex_envio_kernel_scheduler = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_envio_swap = PTHREAD_MUTEX_INITIALIZER;

bool enviar_paquete_seguro(int socket, Paquete *paquete) {
    if (socket == socket_kernel_scheduler && socket_kernel_scheduler != -1) {
        pthread_mutex_lock(&mutex_envio_kernel_scheduler);
        bool ok = (enviar_paquete)(socket, paquete);
        pthread_mutex_unlock(&mutex_envio_kernel_scheduler);
        return ok;
    } else if (socket == socket_swap && socket_swap != -1) {
        pthread_mutex_lock(&mutex_envio_swap);
        bool ok = (enviar_paquete)(socket, paquete);
        pthread_mutex_unlock(&mutex_envio_swap);
        return ok;
    } else {
        return (enviar_paquete)(socket, paquete);
    }
}
