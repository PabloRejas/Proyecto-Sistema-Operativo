#include "km_base.h"

void atender_cliente(int socket_descriptor) {

    Paquete handshake;
    recibir_paquete(socket_descriptor, &handshake);

    switch (handshake.operacion) {
        case HANDSHAKE_CPU: {
            uint32_t id_cpu = buffer_leer_uint32(&handshake.payload);
            log_info(logger, "CPU ID: %d Conectada", id_cpu);
            break;
                            }
        case HANDSHAKE_KS:
            log_info(logger, "Kernel Scheduler Conectado -- FD: %d", socket_descriptor);
            break;
        case HANDSHAKE_MS:
            log_info(logger, "Memory Stick Conectado");
            break;
        case HANDSHAKE_SWAP:
            log_info(logger, "SWAP Conectado");
            break;

        default:
            log_warning(logger, "Handshake desconocido: %d", handshake.operacion);
            liberar_paquete(&handshake);
            liberar_conexion(socket_descriptor);
            return;
    }
    liberar_paquete(&handshake);

    enviar_handshake(socket_descriptor, HANDSHAKE_OK);

    while (1) {
        Paquete recibido;
        bool ok = recibir_paquete(socket_descriptor, &recibido);
        if (!ok)
            break;

        if (recibido.operacion == CLIENTE_DESCONECTADO) break;
        log_info(logger, "Operación recibida: %d", recibido.operacion);

    //Segun la operacion recibida, se llama a la funcion correspondiente
        switch (recibido.operacion) {
            
                case OP_RECIBIR_MEMORIA_MEMORY_STICK:
                

                //recibo la memoria del Memory Stick que se conectò
                uint32_t tamanio = buffer_leer_uint32(&recibido.payload);

                // MARCOS: cambié todo. Esta función ya no hace falta :_)
                //uint32_t tamanio = recibir_tamanio_ms(socket_descriptor);

                //Ahora que tengo su memoria y su socket puedo registrarlo en la maldita lista del maldito proceso
                registrar_memory_stick(socket_descriptor, tamanio);
                  
                break;
                

                case SOLICITAR_CONTEXTO:

                //Envio el contexto de ejecucion del proceso solicitado por la CPU
                enviar_contexto(socket_descriptor, &recibido);

             
                break;

                case SOLICITAR_INSTRUCCION:
               
                //recibo el pid y el pc de la instruccion solicitada
                enviar_instruccion(socket_descriptor, &recibido);
               
                //uint32_t pid, pc;
               //char* instruccion_Solicitada = obtener_instruccion(uint32_t pid, pc);
                
                break;
            
            //esto bueno, sera algo asi KS-MS-IO

                case OP_ESCRIBIR_MEMORY_STICK:
            // escribir_memoria(uint32_t direccion_logica, uint32_t tamanio);
                break;

                case OP_LEER_MEMORY_STICK:
            // leer_memoria(uint32_t direccion_logica, uint32_t tamanio);
                break;

                default:
                    log_warning(logger, "Operación desconocida: %d", recibido.operacion);
                    break;
                }  
                
    }
}


void* thread_atender_cliente(void *arg) {
    int socket_cliente = *(int*) arg;
    free(arg);
    atender_cliente(socket_cliente);
    liberar_conexion(socket_cliente);
    return NULL;
}
