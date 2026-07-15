#include "set_instrucciones.h"
#include "mmu.h"

/*
 * Todas las funciones que empiecen en instruccion_ son instrucciones.
 *
 * El resto se puede pensar como "microoperaciones" xD
 */

void instruccion_noop(char **operandos) { }

typedef enum {
    REGISTRO_8 = sizeof(uint8_t),
    REGISTRO_32 = sizeof(uint32_t)
} TamanioRegistro;

static uint32_t leer_registro(void *registro, TamanioRegistro tamanio) {
    uint32_t valor;
    if (tamanio == REGISTRO_8) {
        valor = *(uint8_t*)registro;
        // El cast automático de uint8_t a uint32_t llena con ceros el número y no estoy loco
        assert((valor & 0xffffff00) == 0);
    }
    else
        valor = *(uint32_t*)registro;
    return valor;
}
static void escribir_registro(void *registro, TamanioRegistro tamanio, uint32_t valor) {
  // Comparo los punteros. Hay un único registro PC en todo el programa. Por eso
  // funciona.
  if (registro == &cpu.registros.pc)
      // Le resto 1 para compensar el pc++ que viene más tarde (medio hacky pero funciona)
      cpu.registros.pc = valor-1;
  else if (tamanio == REGISTRO_8)
      *(uint8_t*)registro = valor;
  else
      *(uint32_t*)registro = valor;
}

/* Retorna un puntero al campo dentro de cpu.registros que corresponde al nombre
 * del registro.
 */
static void *buscar_registro(const char *nombre, TamanioRegistro *tamanio) {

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
    void *registro = buscar_registro(operandos[0], &tamanio_registro);
    uint32_t valor = strtoul(operandos[1], NULL, 10);

    escribir_registro(registro, tamanio_registro, valor);
}

typedef enum {
    SUMA,
    RESTA
} TipoOperacion;

static void operacion_binaria(char **operandos, TipoOperacion tipo) {
    unsigned tamanio_registro_destino;
    unsigned tamanio_registro_origen;
    void *registro_destino = buscar_registro(operandos[0], &tamanio_registro_destino);
    void *registro_origen  = buscar_registro(operandos[1], &tamanio_registro_origen);

    if (tamanio_registro_destino != tamanio_registro_origen)
        log_warning(logger, "operando entre registros de tamaños diferentes");

    uint32_t destino = leer_registro(registro_destino, tamanio_registro_destino);
    uint32_t origen  = leer_registro(registro_origen, tamanio_registro_origen);

    if (tipo == SUMA)
        escribir_registro(registro_destino, tamanio_registro_destino, destino+origen);
    else // Resta
        escribir_registro(registro_destino, tamanio_registro_destino, destino-origen);
}
void instruccion_sum(char **operandos) {
    operacion_binaria(operandos, SUMA);
}
void instruccion_sub(char **operandos) {
    operacion_binaria(operandos, RESTA);
}

void instruccion_mov_in(char **operandos) {
    TamanioRegistro tamanio_registro;
    void *registro_datos = buscar_registro(operandos[0], &tamanio_registro);
    mmu_sincronizar_memory_sticks();
    mmu_leer_memoria(cpu.registros.si, registro_datos, tamanio_registro);
    liberar_mmu();
}
void instruccion_mov_out(char **operandos) {
    TamanioRegistro tamanio_registro;
    void *registro_datos = buscar_registro(operandos[0], &tamanio_registro);
    mmu_sincronizar_memory_sticks();
    mmu_escribir_memoria(cpu.registros.di, registro_datos, tamanio_registro);
    liberar_mmu();
}
void instruccion_jnz(char **operandos) {

    TamanioRegistro tamanio_registro;
    void *registro = buscar_registro(operandos[0], &tamanio_registro);

    uint32_t valor = leer_registro(registro, tamanio_registro);
    if (valor)
        escribir_registro(&cpu.registros.pc, REGISTRO_32, strtoul(operandos[1], NULL, 10));
}
void instruccion_copy_mem(char **operandos) {

    uint32_t registro_tamanio; {
        TamanioRegistro tamanio;
        void *registro = buscar_registro(operandos[0], &tamanio);
        registro_tamanio = leer_registro(registro, tamanio);
    }

    mmu_sincronizar_memory_sticks();
    void *buffer = malloc(registro_tamanio);
    mmu_leer_memoria(cpu.registros.si, buffer, registro_tamanio);
    mmu_escribir_memoria(cpu.registros.di, buffer, registro_tamanio);
    free(buffer);
    liberar_mmu();
}


/* ~~~~~~~~~~~~~~~~~~~~ SYSCALLS ~~~~~~~~~~~~~~~~~~~~ */

/*lucas(4/6):te toque las syscalls de aca,  estabas haciendo "Paquete paq = { .operacion = X };"
y el payload quedaba en NULL,entonces cuando hacias buffer_agregar_uint32 no se agregaba nada
y enviar_paquete mandaba nada xd
te lo cambie a "crear_paquete(&paq, X);" q por dentro inicializa bien el buffer
lo cache probando los SYSCALL_MEM_ALLOC/FREE en KS, estaba re trabado pensando q era el codigo de KS y al final era esto
te lo aplique en las 6 syscalls del archivo (mutex, mem_alloc, mem_free, io, init_proc, exit), abajo te las marque*/

static void operacion_mutex(const op_code operacion, const char *nombre_mutex) {
    Paquete paq;
    crear_paquete(&paq, operacion);
    buffer_agregar_uint32(&paq.payload, cpu.identificador);
    buffer_agregar_uint32(&paq.payload, cpu.pid);
    buffer_agregar_string(&paq.payload, nombre_mutex);
    enviar_paquete(cpu.socket_kernel_scheduler, &paq);
    liberar_paquete(&paq);
}
void syscall_mutex_create(char **operandos) {
    operacion_mutex(SYSCALL_MUTEX_CREATE, operandos[0]);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}
void syscall_mutex_lock(char **operandos) {
    operacion_mutex(SYSCALL_MUTEX_LOCK, operandos[0]);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}
void syscall_mutex_unlock(char **operandos) {
    operacion_mutex(SYSCALL_MUTEX_UNLOCK, operandos[0]);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}

void syscall_mem_alloc(char **operandos) {
    uint32_t id_segmento = strtoull(operandos[0], NULL, 10);
    uint32_t tamanio     = strtoull(operandos[1], NULL, 10);

    Paquete paq;
    crear_paquete(&paq, SYSCALL_MEM_ALLOC);
    buffer_agregar_uint32(&paq.payload, cpu.identificador);
    buffer_agregar_uint32(&paq.payload, cpu.pid);
    buffer_agregar_uint32(&paq.payload, id_segmento);
    buffer_agregar_uint32(&paq.payload, tamanio);
    enviar_paquete(cpu.socket_kernel_scheduler, &paq);
    liberar_paquete(&paq);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}
void syscall_mem_free(char **operandos) {
    uint32_t id_segmento = strtoull(operandos[0], NULL, 10);
    Paquete paq;
    crear_paquete(&paq, SYSCALL_MEM_FREE);
    buffer_agregar_uint32(&paq.payload, cpu.identificador);
    buffer_agregar_uint32(&paq.payload, cpu.pid);
    buffer_agregar_uint32(&paq.payload, id_segmento);
    enviar_paquete(cpu.socket_kernel_scheduler, &paq);
    liberar_paquete(&paq);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}

static void pedir_io(const char *dispositivo, uint32_t arg_io, uint32_t arg_km) {
    Paquete paq;
    crear_paquete(&paq, SYSCALL_IO);
    buffer_agregar_uint32(&paq.payload, cpu.identificador);
    buffer_agregar_uint32(&paq.payload, cpu.pid);
    buffer_agregar_string(&paq.payload, dispositivo);
    buffer_agregar_uint32(&paq.payload, arg_io);
    buffer_agregar_uint32(&paq.payload, arg_km);
    enviar_paquete(cpu.socket_kernel_scheduler, &paq);
    liberar_paquete(&paq);
}
void syscall_sleep(char **operandos) {
    uint32_t tiempo = strtoull(operandos[0], NULL, 10);
    pedir_io("SLEEP", tiempo, 0);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}
void syscall_stdin(char **operandos) {

    uint32_t direccion, tamanio; {
        uint32_t tam_registro;
        void *dir_registro;

        dir_registro = buscar_registro(operandos[0], &tam_registro);
        direccion = leer_registro(dir_registro, tam_registro);

        dir_registro = buscar_registro(operandos[1], &tam_registro);
        tamanio = leer_registro(dir_registro, tam_registro);
    }
    TraduccionDeDireccion t = traducir_direccion(direccion, tamanio);
    pedir_io("STDIN", tamanio, t.dir_fisica);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}
void syscall_stdout(char **operandos) {
    uint32_t direccion, tamanio; {
        uint32_t tam_registro;
        void *dir_registro;

        dir_registro = buscar_registro(operandos[0], &tam_registro);
        direccion = leer_registro(dir_registro, tam_registro);

        dir_registro = buscar_registro(operandos[1], &tam_registro);
        tamanio = leer_registro(dir_registro, tam_registro);
    }
    TraduccionDeDireccion t = traducir_direccion(direccion, tamanio);
    pedir_io("STDOUT", tamanio, t.dir_fisica);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}

void syscall_init_proc(char **operandos) {
    char *path_instrucciones = operandos[0];
    uint32_t prioridad = strtoull(operandos[1], NULL, 10);

    Paquete paq;
    crear_paquete(&paq, SYSCALL_INIT_PROC);
    buffer_agregar_uint32(&paq.payload, cpu.identificador);
    buffer_agregar_uint32(&paq.payload, cpu.pid);
    buffer_agregar_string(&paq.payload, path_instrucciones);
    buffer_agregar_uint32(&paq.payload, prioridad);
    enviar_paquete(cpu.socket_kernel_scheduler, &paq);
    liberar_paquete(&paq);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}

void syscall_exit(char **operandos) {
    Paquete paq;
    crear_paquete(&paq, SYSCALL_EXIT);
    buffer_agregar_uint32(&paq.payload, cpu.identificador);
    buffer_agregar_uint32(&paq.payload, cpu.pid);
    enviar_paquete(cpu.socket_kernel_scheduler, &paq);
    liberar_paquete(&paq);
    cpu.estado = CPU_SYSCALL_EJECUTADA;
}

/* No usé diccionario porque esto es constante en todo el programa. Nunca van a
 * aparecer nuevas instrucciones que haya que meter en la tabla. Y esto me
 * parece más simple.
 */
const EntradaTablaInstrucciones tabla_instrucciones[] = {
    // Instrucciones "normales"
    { "NOOP",     instruccion_noop },
    { "SET",      instruccion_set },
    { "MOV_IN",   instruccion_mov_in },
    { "MOV_OUT",  instruccion_mov_out },
    { "SUM",      instruccion_sum },
    { "SUB",      instruccion_sub },
    { "JNZ",      instruccion_jnz },
    { "COPY_MEM", instruccion_copy_mem },

    // Instrucciones de syscall
    { "MUTEX_CREATE", syscall_mutex_create },
    { "MUTEX_LOCK",   syscall_mutex_lock },
    { "MUTEX_UNLOCK", syscall_mutex_unlock },
    { "MEM_ALLOC",    syscall_mem_alloc },
    { "MEM_FREE",     syscall_mem_free },
    { "SLEEP",        syscall_sleep },
    { "STDOUT",       syscall_stdout },
    { "STDIN",        syscall_stdin }, //Lucas: ame la estructura, muy geometyrica :O
    { "INIT_PROC",    syscall_init_proc },
    { "EXIT",         syscall_exit },
};
const unsigned cantidad_instrucciones = TAMANIO_ARRAY_ESTATICO(tabla_instrucciones);
