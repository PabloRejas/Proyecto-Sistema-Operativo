#include "ks_base.h"
#include "ks_conexiones.h"
#include "ks_colas.h"

// ---------------------- CONECTAR A KM COMO CLIENTE -----------------------
int conectar_kernel_memory(void){
    char *ip = config_get_string_value(config, "IP_KERNEL_MEMORY");
    char *puerto = config_get_string_value(config, "PUERTO_KERNEL_MEMORY");
    log_info(logger, "Conectando con Kernel Memory en %s:%s...", ip, puerto);

    socket_kernel_memory = crear_conexion(ip, puerto);
    enviar_handshake(socket_kernel_memory, HANDSHAKE_KS);
    op_code respuesta = recibir_handshake(socket_kernel_memory);

    if (respuesta == HANDSHAKE_OK){
        log_info(logger, "## Conectado a Kernel Memory");
        return 0;}

    log_error(logger, "Handshake fallido con KMemory");
    return -1;
}
//------------------------------------------------------------------------------

void iniciar_servidor_kernel_scheduler(void){
    // levantar el server socket
    char *puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    socket_servidor = iniciar_servidor(puerto_escucha);
    log_info(logger, "Escuchando en puerto %s...", puerto_escucha);

    // loop infinito aceptando clientes
    while (1){
        int socket_cliente = esperar_cliente(socket_servidor);
        if (socket_cliente == -1)
            continue;

        int *socket_para_hilo = malloc(sizeof(int));
        *socket_para_hilo = socket_cliente;
        
        pthread_t hilo_atencion;
        pthread_create(&hilo_atencion, NULL, thread_atender_cliente, socket_para_hilo);
        pthread_detach(hilo_atencion);
    }
}
// =============== ATENDER CLIENTE COMO SERVIDOR -======================================================
void atender_cliente(int socket_descriptor){
    Paquete handshake;
    recibir_paquete(socket_descriptor, &handshake);

    switch (handshake.operacion){
  //~~~~~~~~~~~~~~~~~~~+~~~~~~~~~~~~~ la CPU acisa al identificarse ~~~~~~~~~~~~~~~~
    case HANDSHAKE_CPU:{
        uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
        log_info(logger, "## CPU %d Conectada", id_cpu);
        registrar_cpu(id_cpu, socket_descriptor); //lucas(8/5): sin esto la CPU se conecta pero el planificador nunca le manda nada
        break;
    }
    case HANDSHAKE_IO:
        log_info(logger, "IO Conectada");
        break;
    default:
        log_warning(logger, "Handshake desconocido: %d", handshake.operacion);
        liberar_paquete(&handshake);
        liberar_conexion(socket_descriptor);
        return;
    }
    liberar_paquete(&handshake);
    enviar_handshake(socket_descriptor, HANDSHAKE_OK);

    while (1){
        Paquete paquete;
        bool ok = recibir_paquete(socket_descriptor, &paquete);
        if (!ok)
            break; // cliente desconectado

        log_info(logger, "Operación recibida: %d", paquete.operacion);
        liberar_paquete(&paquete);
    }
}

void *thread_atender_cliente(void *arg){
    int socket_cliente = *(int *)arg;
    free(arg);
    atender_cliente(socket_cliente);
    liberar_conexion(socket_cliente);
    return NULL;
}