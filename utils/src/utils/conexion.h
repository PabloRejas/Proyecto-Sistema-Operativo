#ifndef __CONEXION_H__
#define __CONEXION_H__
#define CLIENTE_DESCONECTADO ((op_code)-1)

#include "serializacion.h"
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>

typedef enum{
    HANDSHAKE_CPU,
    HANDSHAKE_CPU_INTERRUPCIONES,
    HANDSHAKE_KS,
    HANDSHAKE_KM,
    HANDSHAKE_MS,
    HANDSHAKE_IO,
    HANDSHAKE_SWAP,
    HANDSHAKE_OK,
    MENSAJE,
    PAQUETE,
 // ----------------- CHECKPOINT 2 --------------------
    ENVIAR_PID,
    DEVOLVER_PID,
    FIN_QUANTUM, // INTERRUPCION //lucas(15/6): ya lo hace PEDIDO_DESALOJO_INTERRUPCION, codigo muerto

    SOLICITAR_CONTEXTO,
    ENVIAR_CONTEXTO,
    SOLICITAR_INSTRUCCION,
    ENVIAR_INSTRUCCION,

    CREAR_PROCESO,
    PROCESO_CREADO_OK,
    FINALIZAR_PROCESO,

    SYSCALL_IO,
    SYSCALL_MUTEX_CREATE,//lucas(26/5): separamos el MUTEX en 3, asi cada syscall es atomica y el switch del KS sale directo sin strcmp
    SYSCALL_MUTEX_LOCK,
    SYSCALL_MUTEX_UNLOCK,
    SYSCALL_EXIT,
    SYSCALL_MEM_ALLOC,
    SYSCALL_MEM_FREE,
    SYSCALL_INIT_PROC,

    PETICION_IO, // Marcos(17/7): Ex-SYSCALL_IO. Los separé porque se usaba de una manera entre CPU y KS y de otra entre KS e IO.
                 //               Igual no importa mucho porque IO ni se fija el opcode xd
    IO_FINALIZADA, // INTERRUPCION
    IO_STDIN_FINALIZADA,

    PEDIDO_COMPACTACION, //lucas(15/6): es lo mismo OP_SOLICITAR_COMPACTACION,
    FIN_COMPACTACION, //lucas(15/6): es lo mismo OP_INICIAR_FINALIZADA
    ESPACIO_LIBRE, //KM le envia el espacio total al KS ya que se dispone de mas memoria

    OP_RECIBIR_MEMORIA_MEMORY_STICK,
    OP_ESCRIBIR_MEMORY_STICK,
    OP_LEER_MEMORY_STICK,

    MEMORIA_CORRUPTA, 
    BSOD, 
    
    OP_SOLICITAR_COMPACTACION, //lucas(15/6): es lo mismo que PEDIDO_COMPACTACION, no lo puedo dejar comentado porque afectara el orden para los siguientes OP y es un embole la verdad xd
    OP_INICIAR_COMPACTACION,
    OP_COMPACTACION_FINALIZADA, //lucas(15/6): es lo mismo que FIN_COMPACTACION, no lo puedo dejar comentado porque afectara el orden para los siguientes OP y es un embole la verdad xd

    ERR_SEG_FAULT,
    EXITO_LECTURA,
    EXITO_ESCRITURA,

    EXITO_MEM_FREE,
    ERROR_MEM_FREE,

    OP_MEM_ALLOC, //lucas(15/6):no lo puedo dejar comentado porque afectara el orden para los siguientes OP y es un embole la verdad xd
    OP_MEM_FREE, //lucas(15/6):no lo puedo dejar comentado porque afectara el orden para los siguientes OP y es un embole la verdad xd

    CREAR_SEGMENTO, // lucas(15/6): es lo mismo (en el grupo en la parte de diagramas lo habia puesto) OP_MEM_ALLOC,
    ELIMINAR_SEGMENTO, //lucas(15/6): es lo mismo OP_MEM_FREE,
    RESPUESTA_SEGMENTO,

    LEER_BLOQUE_SWAP,
    ESCRIBIR_BLOQUE_SWAP,
    OK_SWAP,
    DATOS_BLOQUE_SWAP,

    SUSPENDER_PROCESO, //lucas(6/6): KS-->KM: pasa los segmentos del proceso a SWAP
    DESUSPENDER_PROCESO, //lucas(6/6): KS-->KM: restaura los segmentos desde SWAP

    PEDIDO_DESALOJO_INTERRUPCION, // marcos(14/6): cuando CPU procesa una interrupción,
                                  // le devuelve a KS el PID con el motivo de la interrupción

    LISTAR_MEMORY_STICKS, // Al traducir una dirección lógica, CPU debe conocer los Memory Sticks que están conectados en ese momento

    // Para el handshake entre KM y MS
    HANDSHAKE_MS_PUERTO_ERROR,
    HANDSHAKE_MS_PUERTO_OK,
} op_code;

/* Agrupa un op_code con un Buffer (para enviar todo junto) (capa de abstracción) */
typedef struct {
    op_code operacion;
    Buffer payload;
} Paquete;

// Inicializa con el op_code un paquete vacío
void crear_paquete(Paquete *paquete, op_code operacion);

// Libera toda la memoria dinámica del paquete, excepto los datos deserializados
void liberar_paquete(Paquete *paquete);

// Funciones helper de redes
char *ip_a_string(uint32_t ip, char string[INET_ADDRSTRLEN]);


// Funciones de SERVIDOR

// Crea un servidor. Si falla, finaliza el programa con un error
int iniciar_servidor(const char *puerto);
// Crea un servidor. Si falla, retorna -1
int intentar_iniciar_servidor(const char *puerto);

int esperar_cliente(int socket_servidor);
// esperar_cliente pero extendida
typedef struct {
    int socket;
    uint32_t ip;
} t_socket_e_ip;
t_socket_e_ip esperar_cliente_con_ip(int socket_servidor);

//Funciones de CLIENTE
int crear_conexion(const char *ip, const char *puerto);

// HANDSHAKE y CODIGO
void enviar_handshake(int socket_descriptor, op_code quien_soy);
op_code recibir_handshake(int socket_descriptor);
void enviar_codigo(int socket_descriptor, op_code codigo_operacion);
op_code recibir_codigo(int socket_descriptor);
void liberar_conexion(int socket_descriptor);

/* FUNCIONES PARA ENVIAR Y RECIBIR. ORDENADAS DE MÁS "LOW LEVEL" A "HIGH LEVEL" */

/* Wrapper para send que se asegura de enviar toda la información en una sola
 * llamada. Retorna false si hubo error. */
bool enviar_bytes(int socket, const void *bytes, ssize_t cantidad_bytes);

/* Wrapper para recv que se asegura de recibir toda la información en una sola
 * llamada. Retorna false si hubo error. */
bool recibir_bytes(int socket, void *bytes, ssize_t cantidad_bytes);


// Enviar por el socket todo el contenido que fue serializado en el buffer.
// Retorna false si hubo error.
bool enviar_buffer(int socket, const Buffer *buffer);

// Crear un nuevo buffer y copiar en él los datos recibidos por el socket. Debe
// liberarse la memoria con destruir_buffer. Retorna false si hubo error.
bool recibir_buffer(int socket, Buffer *buffer);

// Envía un paquete por el socket (con op_code y Buffer). Retorna false si hubo error.
bool enviar_paquete(int socket, const Paquete *paquete);

// Recibe un paquete por el socket (con op_code y Buffer). Retorna false si hubo error.
bool recibir_paquete(int socket, Paquete *paquete);

// Espera a recibir un paquete con cierto op_code y descarta todos los demás.
bool esperar_paquete(Paquete *resultado, op_code operacion_esperada, int socket);


/* Realiza el handshake inicial con el módulo indicado. Retorna el socket.
 *
 * nombre_modulo corresponde al nombre indicado en las claves IP_MODULO y
 * PUERTO_MODULO del archivo config
 */
int conectar_modulo(op_code tipo_handshake, t_config *config, const char *nombre_modulo);

// Igual a conectar_modulo(), pero pudiendo agregar un payload antes de llamar a la función.
int conectar_modulo_con_paquete(const Paquete *paquete, t_config *config, const char *nombre_modulo);

// Crea una conexión y envía el handshake sin validar que se reciba un HANDSHAKE_OK.
// Retorna el socket de la nueva conexión
int nueva_conexion(const Paquete *handshake, t_config *config, const char *nombre_modulo);

#endif
