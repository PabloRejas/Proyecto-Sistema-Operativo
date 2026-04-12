#ifndef __CONEXION_H__
#define __CONEXION_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <stdint.h>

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
int esperar_cliente(int fd_servidor);

//Funciones de CLIENTE
int crear_conexion(const char *ip, const char *puerto);

// Para Handshake y codigos que se envie mas adelante
void enviar_handshake(int fd, op_code quien_soy);
op_code recibir_handshake(int fd);
void enviar_codigo(int fd, op_code cod);
void liberar_conexion(int fd);

#endif
