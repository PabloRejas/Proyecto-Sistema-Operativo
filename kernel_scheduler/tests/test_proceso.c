#include "ks_proceso.h"
#include <assert.h>
#include <stdio.h>
#include <commons/log.h>

t_log *logger;

int main() {
    logger = log_create("test.log", "TEST", false, LOG_LEVEL_ERROR);
    t_proceso *p = crear_proceso(42, 5);
  assert(p != NULL);
  assert(p->pid == 42);
  assert(p->prioridad == 5);
  assert(p->estado == ESTADO_NEW);
  assert(p->quantum_restante == 0);
  assert(strcmp(estado_a_string(ESTADO_READY), "READY") == 0);
  destruir_proceso(p);
  log_destroy(logger);
  printf("paso bien test_proceso \n");
  return 0;
}


