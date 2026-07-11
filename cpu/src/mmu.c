#include "mmu.h"
#include "cpu.h"

#include <commons/memory.h>

static Segmento *buscar_segmento(uint32_t id) {
    for(uint32_t indice = 0; indice < cpu.n_segmentos; indice++) {
        if (cpu.segmentos[indice].id == id)
            return cpu.segmentos+indice;
    }
    return NULL;
}

typedef struct {
    uint32_t nro_segmento;
    uint32_t desplazamiento;
    uint32_t dir_fisica; // = segmento->base + desplazamiento
    Segmento *segmento;
} TraduccionDeDireccion;

static TraduccionDeDireccion
    traducir_direccion(uint32_t dir_logica, uint32_t tamanio_total)
{
    TraduccionDeDireccion t;
    t.nro_segmento = dir_logica / cpu.segment_max_size;
    t.desplazamiento  = dir_logica % cpu.segment_max_size;

    t.segmento = buscar_segmento(t.nro_segmento);
    if (t.segmento == NULL) {
        // No existe el segmento
        t.dir_fisica = 0;
        cpu.estado = CPU_SEG_FAULT_DETECTADO; // el enunciado no lo pide pero yo se lo agrego
        return t;
    }

    if (t.desplazamiento+tamanio_total > t.segmento->limite) {
        log_debug(logger, "SEG_FAULT detectado");
        cpu.estado = CPU_SEG_FAULT_DETECTADO; // PABLO: Lo añado para setear el estado cuando se dio el SEG FAULT pero el KS no tiene implementado el SEG FAULT
    }

    t.dir_fisica = t.segmento->base + t.desplazamiento;
    return t;
}

typedef struct {
    uint32_t base;
    uint32_t tamanio;
    uint32_t ip;
    char *puerto;
} MemoryStick;

static uint32_t nro_memory_sticks = 0;
static MemoryStick *memory_sticks = NULL;

// Para pasarle a qsort()
static int ordenamiento_memory_stick(const void *a, const void *b) {
    uint32_t base_a = ((MemoryStick*)a)->base;
    uint32_t base_b = ((MemoryStick*)b)->base;

    if (base_a < base_b)
        return -1;
    if (base_a == base_b)
        return 0;
    return 1;
}
void mmu_sincronizar_memory_sticks() {
    log_debug(logger, "Pidiendo LISTAR_MEMORY_STICKS a KM");

    Paquete paq = { LISTAR_MEMORY_STICKS };
    enviar_paquete(cpu.socket_kernel_memory, &paq);
    recibir_paquete(cpu.socket_kernel_memory, &paq);
    nro_memory_sticks = buffer_leer_uint32(&paq.payload);

    log_debug(logger, "Recibidos %u memory stick(s)", nro_memory_sticks);

    liberar_mmu();
    memory_sticks = malloc(sizeof(*memory_sticks)*nro_memory_sticks);

    for (uint32_t stick = 0; stick < nro_memory_sticks; stick++) {
        memory_sticks[stick].base    = buffer_leer_uint32(&paq.payload);
        memory_sticks[stick].tamanio = buffer_leer_uint32(&paq.payload);
        memory_sticks[stick].ip      = buffer_leer_uint32(&paq.payload);
        memory_sticks[stick].puerto  = buffer_leer_string(&paq.payload);
    }
    // Ordenar Memory Sticks en orden ascendente de direcciones base.
    //
    // Se supone que llegan ya ordenados desde KM, pero por las dudas hacemos una validación aunque sea :D
    //
    // Me sirve que estén ordenados para facilitar la división de una operación de lectura/escritura.
    qsort(memory_sticks, nro_memory_sticks, sizeof(MemoryStick), ordenamiento_memory_stick);
}

void liberar_mmu() {
    if (memory_sticks == NULL)
        return;
    for (uint32_t i = 0; i < nro_memory_sticks; i++)
        free(memory_sticks[i].puerto);
    free(memory_sticks);

    nro_memory_sticks = 0;
    memory_sticks = NULL;
}

// Busca el memory stick que contenga en su interior a la palabra
// correspondiente a la dirección física pedida.
static uint32_t buscar_memory_stick(uint32_t dir_fisica) {
    for (uint32_t i = 0; i < nro_memory_sticks; i++) {
        uint32_t base = memory_sticks[i].base;
        uint32_t limite = memory_sticks[i].tamanio;
        if (base <= dir_fisica && dir_fisica < base+limite) {
            return i;
        }
    }
    return -1;
}

// La conexión se abre en el momento que se realiza una operación de
// entrada/salida y se cierra cuando dicha operación se completa
static int conectar_ms(uint32_t indice_ms) {
    Paquete paq = { HANDSHAKE_CPU };
    buffer_agregar_uint32(&paq.payload, cpu.identificador);

    int socket; {
        char ip[INET_ADDRSTRLEN];
        ip_a_string(memory_sticks[indice_ms].ip, ip);
        socket = crear_conexion(ip, memory_sticks[indice_ms].puerto);
    }
    enviar_paquete(socket, &paq);
    liberar_paquete(&paq);
    
    recibir_handshake(socket);  // para q reciba el handshake ok y no quede bloqueado en el recv() de la CPU
    return socket;
}

typedef void (*fn_operacion)(uint32_t indice_ms, void *lectura, uint32_t direccion, uint32_t tamanio, uint32_t base_esperada);

static void pedir_lectura(uint32_t indice_ms, void *lectura, uint32_t direccion, uint32_t tamanio, uint32_t base_esperada) {
    (void)base_esperada; // Tal vez debería agregar esto como validación de que
                         // no me estoy salteando regiones de memoria :S

    int socket = conectar_ms(indice_ms);

    Paquete paq = { OP_LEER_MEMORY_STICK };
    buffer_agregar_uint32(&paq.payload, direccion);
    buffer_agregar_uint32(&paq.payload, tamanio);
    enviar_paquete(socket, &paq);
    liberar_paquete(&paq);

    recibir_paquete(socket, &paq);
    if (paq.operacion != EXITO_LECTURA) {
        // TODO
        log_debug(logger, "error de lectura");
    }
    buffer_leer(&paq.payload, lectura, tamanio);
    close(socket);
}

static void pedir_escritura(uint32_t indice_ms, void *datos, uint32_t direccion, uint32_t tamanio, uint32_t base_esperada) {
    (void)base_esperada; // Tal vez debería agregar esto como validación de que
                         // no me estoy salteando regiones de memoria :S

    int socket = conectar_ms(indice_ms);

    Paquete paq = { OP_ESCRIBIR_MEMORY_STICK };
    buffer_agregar_uint32(&paq.payload, direccion);
    buffer_agregar_uint32(&paq.payload, tamanio);
    buffer_agregar(&paq.payload, datos, tamanio);
    enviar_paquete(socket, &paq);
    liberar_paquete(&paq);

    recibir_paquete(socket, &paq);
    if (paq.operacion != EXITO_ESCRITURA) {
        // TODO
        log_debug(logger, "error de escritura");
    }
    close(socket);
}

static void loggear_operacion(const char *accion, const TraduccionDeDireccion t, void *datos, uint32_t tamanio_total) {
    char *hex_string = mem_hexstring_plain(datos, tamanio_total);
    log_info(logger,
            "PID: %u - Acción: %s - Dirección Física: %u:%u - Valor: %s",
            cpu.pid, accion, t.nro_segmento, t.desplazamiento, hex_string);
    free(hex_string);
}

// El "orquestador" de peticiones de memory sticks :P
//
// Se encarga de dividir los accesos a un segmento en sus respectivos MS, ya que
// un segmento puede estar asociado a varios MS y es responsabilidad de la CPU
// dividir esas peticiones. (TODO: explicar mejor :v)
static void enviar_peticiones_a_ms(fn_operacion pedir, void *data, uint32_t tamanio_total, uint32_t dir_fisica) {
    // Busco el memory stick que tenga la base más cercana a la dirección física.
    // Como están ordenados, se devolverá el primero y los siguientes estarán en las posiciones contiguas.
    uint32_t indice_ms = buscar_memory_stick(dir_fisica);
    if (indice_ms == -1)
        goto faltan_memory_sticks;

    uint32_t desplazamiento_ms = dir_fisica - memory_sticks[indice_ms].base;
    uint32_t tamanio_restante = tamanio_total;

    while (1) {
        const uint32_t tamanio_disponible_ms = memory_sticks[indice_ms].tamanio - desplazamiento_ms;

        if (tamanio_restante <= tamanio_disponible_ms) {
            // El último (o el único) Memory Stick a utilizar
            pedir(indice_ms, data, desplazamiento_ms, tamanio_restante, 0);
            break;
        }
        // La operación abarca varios Memory Stick. Al estar ordenados por
        // dirección de base, puedo incrementar el índice para acceder al
        // contiguo. (Salvo que haya un hueco en el medio porque se desconectó y
        // luego se conectó otro lpm (TODO: cómo mierda atiendo ese edge case???) )
        pedir(indice_ms++, data, desplazamiento_ms, tamanio_disponible_ms, 0);
        data = ((uint8_t*)data) + tamanio_disponible_ms;
        tamanio_restante -= tamanio_disponible_ms;
        desplazamiento_ms = 0;

        if (indice_ms >= nro_memory_sticks)
            goto faltan_memory_sticks;
    }
    return;
faltan_memory_sticks:
    log_error(logger, "Faltan Memory Sticks conectados. No se pudo completar la operación");
}

void mmu_leer_memoria(uint32_t dir_logica, void *lectura, uint32_t tamanio_total) {
    TraduccionDeDireccion t = traducir_direccion(dir_logica, tamanio_total);

    enviar_peticiones_a_ms(pedir_lectura, lectura, tamanio_total, t.dir_fisica);

    loggear_operacion("LEER", t, lectura, tamanio_total);
}
void mmu_escribir_memoria(uint32_t dir_logica, void *datos, uint32_t tamanio_total) {
    TraduccionDeDireccion t = traducir_direccion(dir_logica, tamanio_total);

    enviar_peticiones_a_ms(pedir_escritura, datos, tamanio_total, t.dir_fisica);

    loggear_operacion("ESCRIBIR", t, datos, tamanio_total);
}


void mmu_manejar_segfault() {
    Paquete segfault = { ERR_SEG_FAULT };
    buffer_agregar_uint32(&segfault.payload, cpu.pid);

    // La dirección y el tamaño. No sé si son necesarios. Lo puse para ser
    // consistente con el uso que los demás módulos le dan al opcode. Si llegara
    // a ser necesario lo agrego xd
    buffer_agregar_uint32(&segfault.payload, 0); // dirección (placeholder)
    buffer_agregar_uint32(&segfault.payload, 0); // tamaño (placeholder)

    enviar_paquete(cpu.socket_kernel_scheduler, &segfault);
    liberar_paquete(&segfault);
    recibir_pid();
    solicitar_contexto();
}
