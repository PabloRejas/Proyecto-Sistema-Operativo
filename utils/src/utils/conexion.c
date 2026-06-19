 #include "conexion.h"

char *ip_a_string(uint32_t ip, char string[INET_ADDRSTRLEN]) {
    struct sockaddr_in sa;
    sa.sin_addr.s_addr = ip;
    inet_ntop(AF_INET, &sa.sin_addr, string, INET_ADDRSTRLEN);
    return string;
}

/*
 * Manejo de errores genérico para las conexiones
 *
 * funcion: función que dio error
 * donde: dónde se llamó a la función que dio error. Se puede usar __FUNCTION__
 */
static int informar_error_servidor(const char *funcion, const char *donde, const char *puerto) {
    assert(logger != NULL);

    log_error(
        logger, "ERROR %s en %s: %s [puerto=%s]",
        funcion, donde, strerror(errno), puerto
    );
    return EXIT_FAILURE; // Para llamar a exit() en una línea
}

//----------- Funciones de SERVIDOR -----------------------------
int iniciar_servidor(const char *puerto){
    int socket = intentar_iniciar_servidor(puerto);
    if (socket == -1)
        exit(EXIT_FAILURE);
    return socket;
}
int intentar_iniciar_servidor(const char *puerto) {

    const char *mensaje_error = NULL;
    int socket_servidor = -1;

    struct addrinfo hints = {0}, *direccion_servidor;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    int error = getaddrinfo(NULL, puerto, &hints, &direccion_servidor);
    if (error != 0) {
        mensaje_error = "getaddrinfo";
        goto limpieza_y_error;
    }

    socket_servidor = socket(
        direccion_servidor->ai_family, 
        direccion_servidor->ai_socktype, 
        direccion_servidor->ai_protocol
    );
    if (socket_servidor == -1) {
        mensaje_error = "socket";
        goto limpieza_y_error;
    }

    // Asociamos el Socket a un puerto
    int opcion_reutilizar = 1;
    setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEPORT, 
        &opcion_reutilizar, sizeof(opcion_reutilizar));

    // Escuchamos las conexiones entrantes
    error = bind(socket_servidor, direccion_servidor->ai_addr, direccion_servidor->ai_addrlen);
    if(error != 0) {
        mensaje_error = "bind";
        goto limpieza_y_error;
    }

    error = listen(socket_servidor, SOMAXCONN);
    if(error != 0) {
        mensaje_error = "listen";
        goto limpieza_y_error;
    }

    freeaddrinfo(direccion_servidor);

    assert(logger != NULL);
    log_debug(logger, "Servidor escuchando en puerto %s", puerto);
    return socket_servidor;
limpieza_y_error:
    informar_error_servidor(mensaje_error, __FUNCTION__, puerto);
    freeaddrinfo(direccion_servidor);
    if (socket_servidor != -1)
        close(socket_servidor);
    return -1;
}


int esperar_cliente(int socket_servidor) {
    int socket_cliente = accept(socket_servidor, NULL, NULL);
    if (socket_cliente == -1)
        perror("Error en accept()");
    return socket_cliente;
}

t_socket_e_ip esperar_cliente_con_ip(int socket_servidor) {
    struct sockaddr_in direccion_ms;
    socklen_t addrlen = sizeof(direccion_ms);
    t_socket_e_ip cliente;

    cliente.socket = accept(socket_servidor, (struct sockaddr*)&direccion_ms, &addrlen);
    cliente.ip = direccion_ms.sin_addr.s_addr;
    if (cliente.socket == -1)
        perror("Error en accept()");
    return cliente;
}

//-------------- Funciones de CLIENTE -----------------------------------
int crear_conexion(const char *ip, const char *puerto) {

    struct addrinfo hints = {0}, *direccion_servidor;
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    int error = getaddrinfo(ip, puerto, &hints, &direccion_servidor);
    if (error != 0)
        exit(informar_error_servidor("getaddrinfo", __FUNCTION__, puerto));

    int socket_descriptor  = socket(
        direccion_servidor->ai_family, 
        direccion_servidor->ai_socktype, 
        direccion_servidor->ai_protocol);
    if (socket_descriptor  == -1)
       exit(informar_error_servidor("socket", __FUNCTION__, puerto));

    error = connect(socket_descriptor , direccion_servidor->ai_addr, direccion_servidor->ai_addrlen);
    if (errno == ECONNREFUSED) {
        log_error(logger, "Conexión rechazada en %s:%s ¿El server no está iniciado?", ip, puerto);
        exit(EXIT_FAILURE);
    }
    if (error != 0)
        exit(informar_error_servidor("connect", __FUNCTION__, puerto));

    freeaddrinfo(direccion_servidor);

    return socket_descriptor ;
}

// -------------- HANDSHAKE y CODIGOS ----------------------------------
// necesario para enviar/recibir op_codes entre modulos

void enviar_codigo(int socket_descriptor, op_code codigo_operacion) {
    Paquete paq = { .operacion = codigo_operacion };
    enviar_paquete(socket_descriptor, &paq);
}

op_code recibir_codigo(int socket_descriptor) {
    Paquete paq;
    bool ok = recibir_paquete(socket_descriptor, &paq);
    if (!ok)
        paq.operacion = CLIENTE_DESCONECTADO;
    liberar_paquete(&paq);
    return paq.operacion;
}

void enviar_handshake(int socket_descriptor, op_code quien_soy) {
    enviar_codigo(socket_descriptor, quien_soy);
}

op_code recibir_handshake(int socket_descriptor) {
    return recibir_codigo(socket_descriptor);
}

void liberar_conexion(int socket_descriptor) {
    close(socket_descriptor);
}


bool enviar_bytes(int socket, const void *buf, ssize_t size) {
    const uint8_t *puntero_bytes = buf;
    ssize_t bytes_por_enviar = size;
    ssize_t bytes_enviados;

    if (size == 0)
        // Enviar 0 bytes no causa ningún error
        return true;

    while (1) {
        // Casi siempre (pero NO siempre) se enviarán tantos bytes como pidamos.
        // Por eso hay que verificar
        bytes_enviados = send(socket, puntero_bytes, bytes_por_enviar, 0);

        if (bytes_enviados == -1) {
            log_perror(__FUNCTION__, "send");
            return false;
        }
        if (bytes_enviados == 0)
            // El receptor pudo haberse desconectado
            return false;

        if (bytes_enviados >= bytes_por_enviar)
            return true;

        bytes_por_enviar -= bytes_enviados;
        puntero_bytes += bytes_enviados;
    }
}

bool recibir_bytes(int socket, void *buf, ssize_t size) {
    uint8_t *puntero_bytes = buf;
    ssize_t bytes_recibidos;
    ssize_t bytes_por_recibir = size;

    if (size == 0) {
        // parece que intentar recibir 0 bytes bloquea al proceso indefinidamente
        log_warning(logger, "se intentó recibir 0 bytes por un socket :/");
        return true;
    }

    while (1) {
        // Casi siempre (pero NO siempre) se recibirán tantos bytes como pidamos.
        // Por eso hay que verificar
        bytes_recibidos = recv(socket, puntero_bytes, bytes_por_recibir, MSG_WAITALL);
        if (bytes_recibidos == -1) {
            log_perror(__FUNCTION__, "recv");
            return false;
        }
        if (bytes_recibidos == 0)
            // El emisor pudo haberse desconectado
            return false;

        if (bytes_recibidos >= bytes_por_recibir)
            return true;

        bytes_por_recibir -= bytes_recibidos;
        puntero_bytes += bytes_recibidos;
    }
}

bool enviar_buffer(int socket, const Buffer *buffer) {

    bool ok = enviar_bytes(socket, &buffer->size, sizeof(buffer->size));
    if (!ok)
        return false;

    ok = enviar_bytes(socket, buffer->stream, buffer->size);
    if (!ok)
        return false;

    return true;
}

bool recibir_buffer(int socket, Buffer *buffer) {

    buffer->stream = NULL;

    // No sé el tamaño del stream, voy a pedirlo primero
    bool ok = recibir_bytes(socket, &buffer->size, sizeof(buffer->size));
    if (!ok)
        return false;

    buffer->offset = 0;
    if (buffer->size == 0)
        // No queremos bloquear a recv
        return true;

    // Ahora sí sé el tamaño y puedo crear el buffer
    buffer->stream = malloc(buffer->size);
    if (!buffer->stream) {
        log_perror(__FUNCTION__, "malloc");
        abort();
    }
    // TODO: y si uso un realloc? me podría ahorrar unos free() tal vez :o
    // (pero hay que acordarse de inicializar buffer->stream en NULL)

    // Por fin puedo recibir el stream del buffer! :D
    ok = recibir_bytes(socket, buffer->stream, buffer->size);
    if (!ok)
        return false;

    return true;
}


// ---------------- Funciones de paquete ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
void crear_paquete(Paquete *paquete, op_code operacion) {
    paquete->operacion = operacion;
    crear_buffer(&paquete->payload);
}

void liberar_paquete(Paquete *paquete) {
    destruir_buffer(&paquete->payload);
}

bool enviar_paquete(int socket, const Paquete *paquete) {

    bool ok = enviar_bytes(socket, &paquete->operacion, sizeof(paquete->operacion));
    if (!ok)
        return false;

    ok = enviar_buffer(socket, &paquete->payload);
    if (!ok)
        return false;

    return true;
}

bool recibir_paquete(int socket, Paquete *paquete) {
    bool ok = recibir_bytes(socket, &paquete->operacion, sizeof(paquete->operacion));
    if (!ok) {
        crear_paquete(paquete, CLIENTE_DESCONECTADO); // para que el paquete tenga un valor conocido y no datos basura
        return false;
    }

    ok = recibir_buffer(socket, &paquete->payload);
    if (!ok) {
        destruir_buffer(&paquete->payload);
        return false;
    }

    return true;
}

bool esperar_paquete(Paquete *paquete, op_code operacion_esperada, int socket) {
    while(1) {
        if (!recibir_paquete(socket, paquete)) {
            crear_paquete(paquete, CLIENTE_DESCONECTADO);
            return false;
        }
        if (paquete->operacion == operacion_esperada)
            return true;
        // Si uso realloc() en recibir_buffer() me puedo ahorrar esta call :o (meh)
        liberar_paquete(paquete);

        log_warning(logger, "op_code inesperado: %i. Ignorando paquete", paquete->operacion);
    }
}

static void obtener_ip_y_puerto(t_config *config, const char *nombre_modulo, const char **ip, const char **puerto) {
    char ip_key[256] = "IP_";
    char puerto_key[256] = "PUERTO_";

    // Asumo que nunca se va a dar un Buffer Overflow acá (pero por las dudas pongo el assert)
    assert(strlen(nombre_modulo) <= sizeof(puerto_key)-strlen(puerto_key)-1);

    // Concatenar el nombre del módulo al final
    strncat(ip_key, nombre_modulo, sizeof(ip_key)-1);
    strncat(puerto_key, nombre_modulo, sizeof(puerto_key)-1);

    *ip = config_get_string_value(config, ip_key);
    *puerto = config_get_string_value(config, puerto_key);

    if (*ip == NULL || *puerto == NULL) {
        log_error(logger, "No se pudo leer (%s|%s) del config", ip_key, puerto_key);
    }
}

int conectar_modulo(op_code tipo_handshake, t_config *config, const char *nombre_modulo) {
    // Se enviará un paquete con payload vacío
    Paquete paquete;
    crear_paquete(&paquete, tipo_handshake);
    int socket = conectar_modulo_con_paquete(&paquete, config, nombre_modulo);
    return socket;
}
int nueva_conexion(const Paquete *paq_handshake, t_config *config, const char *nombre_modulo) {
    const char *ip, *puerto;
    obtener_ip_y_puerto(config, nombre_modulo, &ip, &puerto);
    int socket = crear_conexion(ip, puerto);
    enviar_paquete(socket, paq_handshake);
    return socket;
}
int conectar_modulo_con_paquete(const Paquete *paq_handshake, t_config *config, const char *nombre_modulo) {
    int socket = nueva_conexion(paq_handshake, config, nombre_modulo);

    Paquete respuesta;
    recibir_paquete(socket, &respuesta);
    if (respuesta.operacion != HANDSHAKE_OK)
        log_error(logger, "Handshake: %s respondió con nro. de op_code %i", nombre_modulo, respuesta.operacion);
    liberar_paquete(&respuesta);

    return socket;
}
