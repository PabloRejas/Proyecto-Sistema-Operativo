#ifndef __CONEXION_H__
#define __CONEXION_H__
#define CLIENTE_DESCONECTADO ((op_code)-1)

#include "base.h"
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>

// para los mensajes entre modulos
typedef enum{
    HANDSHAKE_CPU,
    HANDSHAKE_KS,
    HANDSHAKE_KM,
    HANDSHAKE_MS,
    HANDSHAKE_IO,
    HANDSHAKE_SWAP,
    HANDSHAKE_OK,
    MENSAJE,
    PAQUETE
} op_code;

// Funciones de SERVIDOR
int iniciar_servidor(const char *puerto);
int esperar_cliente(int socket_servidor);

//Funciones de CLIENTE
int crear_conexion(const char *ip, const char *puerto);

// HANDSHAKE y CODIGO
void enviar_handshake(int socket_descriptor, op_code quien_soy);
op_code recibir_handshake(int socket_descriptor);
void enviar_codigo(int socket_descriptor, op_code codigo_operacion);
op_code recibir_codigo(int socket_descriptor);
void liberar_conexion(int socket_descriptor);

/* Realiza el handshake inicial con el módulo indicado. Retorna el socket.
 *
 * nombre_modulo corresponde al nombre indicado en las claves IP_MODULO y
 * PUERTO_MODULO del archivo config
 */
int conectar_modulo(op_code tipo_handshake, t_config *config, char *nombre_modulo);

#endif
