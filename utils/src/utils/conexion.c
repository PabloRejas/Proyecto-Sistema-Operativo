#include "conexion.h"

//----------- Funciones de SERVIDOR -----------------------------
int iniciar_servidor(const char *puerto){

    struct addrinfo hints = {0}, *addr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    getaddrinfo(NULL, puerto, &hints, &addr);

    int fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    // Asociamos el Socket a un puerto
    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
    // Escuchamos las conexiones entrantes
    bind(fd, addr->ai_addr, addr->ai_addrlen);
    listen(fd, SOMAXCONN);
    freeaddrinfo(addr);

    printf("Servidor escuchando en puerto %s\n", puerto);
    return fd;
}

int esperar_cliente(int fd_servidor) {
    int fd_cliente = accept(fd_servidor, NULL, NULL);
    if (fd_cliente == -1)
        perror("Error en accept()");
    return fd_cliente;
}

//-------------- Funciones de CLIENTE -----------------------------------
int crear_conexion(const char *ip, const char *puerto) {

    struct addrinfo hints = {0}, *addr;
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    getaddrinfo(ip, puerto, &hints, &addr);

    int fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    connect(fd, addr->ai_addr, addr->ai_addrlen);
    freeaddrinfo(addr);

    return fd;
}

// -------------- HANDSHAKE y CODIGOS ----------------------------------
// necesario para enviar/recibir op_codes entre modulos

void enviar_codigo(int fd, op_code cod) {
    int c = (int)cod;
    send(fd, &c, sizeof(int), 0);
}

void enviar_handshake(int fd, op_code quien_soy) {
    enviar_codigo(fd, quien_soy);
}

op_code recibir_handshake(int fd) {
    return recibir_codigo(fd); //LUCAS: mas tarde implementare su logica
}

void liberar_conexion(int fd) {
    close(fd);
}

// ---------------- Funciones de paquete (pendiente)
//LUCAS: se van agregar funciones para enviar multiples datos juntos como un paquete (aunque eso es del Chenkpoint 2)
// Ahi es donde tenemos que aplicar lo de serializacion xd