#include "ks_colas.h"
#include <assert.h>
#include <stdio.h>
#include <commons/log.h>

t_log *logger;

int main(){

    logger = log_create("test.log", "TEST", false, LOG_LEVEL_ERROR);
    inicializar_colas();
    assert(list_size(cola_new) == 0);
    assert(list_size(cola_ready) == 0);

    // verifca crear dos procesos y meterlos en ready
    t_proceso *p1 = crear_proceso(1, 0);
    t_proceso *p2 = crear_proceso(2, 0);
    agregar_a_ready(p1);
    agregar_a_ready(p2);
    assert(list_size(cola_ready) == 2);

    // verifica comportamiento FIFO
    t_proceso *sacado = sacar_de_ready();
    assert(sacado->pid == 1);
    assert(list_size(cola_ready) == 1);

    // verifica la commons de dictionary y sacar exec
    asignar_a_exec("CPU_0", p1);
    assert(dictionary_has_key(procesos_en_exec, "CPU_0"));
    t_proceso *de_exec = sacar_de_exec("CPU_0");
    assert(de_exec->pid == 1);

    destruir_colas();
    log_destroy(logger);
    printf("test_colas de KS paso correctamente :D\n");
    return 0;
}
