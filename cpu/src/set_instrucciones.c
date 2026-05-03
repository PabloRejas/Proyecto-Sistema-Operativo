#include "set_instrucciones.h"

/*
 * Todas las funciones que empiecen en instruccion_ son instrucciones.
 *
 * El resto se puede pensar como "microoperaciones" xD
 */

void instruccion_noop(char **operandos) { }

typedef enum {
    REGISTRO_8,
    REGISTRO_32
} TamanioRegistro;

/* Retorna un puntero al campo dentro de cpu.registros que corresponde al nombre
 * del registro.
 */
static void *obtener_registro(const char *nombre, TamanioRegistro *tamanio) {

    static const struct {
        const char *nombre;
        unsigned offset;
        TamanioRegistro tamanio;
    } info_registros[] = {
        {  "PC",  offsetof(Registros,  pc),  REGISTRO_32 },

        {  "AX",  offsetof(Registros,  ax),  REGISTRO_8 },
        {  "BX",  offsetof(Registros,  bx),  REGISTRO_8 },
        {  "CX",  offsetof(Registros,  cx),  REGISTRO_8 },
        {  "DX",  offsetof(Registros,  dx),  REGISTRO_8 },

        { "EAX",  offsetof(Registros, eax),  REGISTRO_32 },
        { "EBX",  offsetof(Registros, ebx),  REGISTRO_32 },
        { "ECX",  offsetof(Registros, ecx),  REGISTRO_32 },
        { "EDX",  offsetof(Registros, edx),  REGISTRO_32 },

        {  "SI",  offsetof(Registros,  si),  REGISTRO_32 },
        {  "DI",  offsetof(Registros,  di),  REGISTRO_32 },
    };

    for (int i = 0; i < TAMANIO_ARRAY_ESTATICO(info_registros); i++) {
        if (!strcmp(info_registros[i].nombre, nombre)) {
            *tamanio = info_registros[i].tamanio;
            return ((uint8_t*)(&cpu.registros)) + info_registros[i].offset;
        }
    }
    log_error(logger, "registro no válido: %s", nombre);

    // Un valor default (solo porque sí)
    *tamanio = REGISTRO_32;
    return &cpu.registros.eax;
}

void instruccion_set(char **operandos) {
    TamanioRegistro tamanio_registro;
    void *registro = obtener_registro(operandos[0], &tamanio_registro);
    uint32_t valor = strtoul(operandos[1], NULL, 10);

    if (tamanio_registro == REGISTRO_8)
        *(uint8_t*)registro = valor;
    else
        *(uint32_t*)registro = valor;
}

typedef enum {
    SUMA,
    RESTA
} TipoOperacion;

static void operacion_binaria(char **operandos, TipoOperacion tipo) {
    unsigned tamanio_registro_destino;
    unsigned tamanio_registro_origen;
    void *registro_destino = obtener_registro(operandos[0], &tamanio_registro_destino);
    void *registro_origen  = obtener_registro(operandos[1], &tamanio_registro_origen);

    if (tamanio_registro_destino != tamanio_registro_origen)
        log_warning(logger, "operando entre registros de tamaños diferentes");

    if (tipo == SUMA) {
        if (tamanio_registro_destino == REGISTRO_8)
            *(uint8_t*)registro_destino += *(uint8_t*)registro_origen;
        else
            *(uint32_t*)registro_destino += *(uint32_t*)registro_origen;
    } else {
        // Resta
        if (tamanio_registro_destino == REGISTRO_8)
            *(uint8_t*)registro_destino -= *(uint8_t*)registro_origen;
        else
            *(uint32_t*)registro_destino -= *(uint32_t*)registro_origen;
    }
}
void instruccion_sum(char **operandos) {
    operacion_binaria(operandos, SUMA);
}
void instruccion_sub(char **operandos) {
    operacion_binaria(operandos, RESTA);
}

// TODO (no hice las que acceden a memoria)
void instruccion_mov_in(char **operandos) { }
void instruccion_mov_out(char **operandos) { }
void instruccion_jnz(char **operandos) {

    TamanioRegistro tamanio_registro;
    void *registro = obtener_registro(operandos[0], &tamanio_registro);

    uint32_t copia_registro;
    if (tamanio_registro == REGISTRO_8)
        // El cast debería llenar con ceros el número xD
        copia_registro = *(uint8_t*)registro;
    else
        copia_registro = *(uint32_t*)registro;

    if (copia_registro) {
        uint32_t pc_nuevo = strtoul(operandos[1], NULL, 10);
        // Le resto 1 para compensar el pc++ que viene más tarde (medio hacky pero funciona)
        cpu.registros.pc = pc_nuevo-1;
    }
}
void instruccion_copy_mem(char **operandos) { }

/* No usé diccionario porque esto es constante en todo el programa. Nunca van a
 * aparecer nuevas instrucciones que haya que meter en la tabla. Y esto me
 * parece más simple.
 */
const EntradaTablaInstrucciones tabla_instrucciones[] = {
    // Instrucciones "normales"
    { "NOOP",     instruccion_noop },
    { "SET",      instruccion_set },
    { "MOV_IN",   instruccion_mov_in }, // TODO
    { "MOV_OUT",  instruccion_mov_out }, // TODO
    { "SUM",      instruccion_sum },
    { "SUB",      instruccion_sub },
    { "JNZ",      instruccion_jnz },
    { "COPY_MEM", instruccion_copy_mem }, // TODO

    // Instrucciones de syscall (TODO)
    { "MUTEX_CREATE", instruccion_noop },
    { "MUTEX_LOCK",   instruccion_noop },
    { "MUTEX_UNLOCK", instruccion_noop },
    { "MEM_ALLOC",    instruccion_noop },
    { "MEM_FREE",     instruccion_noop },
    { "SLEEP",        instruccion_noop },
    { "STDOUT",       instruccion_noop },
    { "STDIN",        instruccion_noop }, //Lucas: ame la estructura, muy geometyrica :O
    { "INIT_PROC",    instruccion_noop },
    { "EXIT",         instruccion_noop },
};
const unsigned cantidad_instrucciones = TAMANIO_ARRAY_ESTATICO(tabla_instrucciones);
