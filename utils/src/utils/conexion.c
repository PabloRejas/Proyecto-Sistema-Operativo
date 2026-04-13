#include "conexion.h"

/*
 * Manejo de errores genérico para las conexiones
 *
 * funcion: función que dio error
 * donde: dónde se llamó a la función que dio error. Se puede usar __FUNCTION__
 */
static void finalizar_con_error(const char *funcion, const char *donde, const char *puerto) {
    assert(logger != NULL);

    log_error(
        logger, "ERROR %s en %s: %s [puerto=%s]",
        funcion, donde, strerror(errno), puerto
    );
    exit(EXIT_FAILURE);
}

//----------- Funciones de SERVIDOR -----------------------------
int iniciar_servidor(const char *puerto){

    struct addrinfo hints = {0}, *addr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int error = getaddrinfo(NULL, puerto, &hints, &addr);
    if (error != 0)
        finalizar_con_error("getaddrinfo", __FUNCTION__, puerto);

    int fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    if (fd == -1)
        finalizar_con_error("socket", __FUNCTION__, puerto);

    // Asociamos el Socket a un puerto
    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));

    // Escuchamos las conexiones entrantes
    error = bind(fd, addr->ai_addr, addr->ai_addrlen);
    if(error != 0)
        finalizar_con_error("bind", __FUNCTION__, puerto);

    error = listen(fd, SOMAXCONN);
    if(error != 0)
        finalizar_con_error("listen", __FUNCTION__, puerto);

    freeaddrinfo(addr);

    assert(logger != NULL);
    log_debug(logger, "Servidor escuchando en puerto %s\n", puerto);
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

    int error = getaddrinfo(ip, puerto, &hints, &addr);
    if (error != 0)
        finalizar_con_error("getaddrinfo", __FUNCTION__, puerto);

    int fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    if (fd == -1)
       finalizar_con_error("socket", __FUNCTION__, puerto);

    error = connect(fd, addr->ai_addr, addr->ai_addrlen);
    if (errno == ECONNREFUSED) {
        log_error(logger, "Conexión rechazada en %s:%s ¿El server no está iniciado?", ip, puerto);
        exit(EXIT_FAILURE);
    }
    if (error != 0)
        finalizar_con_error("connect", __FUNCTION__, puerto);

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
    
    //recv(fd, &fd, sizeof(int), 0);
    // MARCOS: comenté la función (sólo para que me compile xd)
    return -1; // recibir_codigo(fd); //LUCAS: mas tarde implementare su logica
}

void liberar_conexion(int fd) {
    close(fd);
}

// ---------------- Funciones de paquete (pendiente)
//LUCAS: se van agregar funciones para enviar multiples datos juntos como un paquete (aunque eso es del Chenkpoint 2)
// Ahi es donde tenemos que aplicar lo de serializacion xd
