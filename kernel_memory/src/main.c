#include "km_inicializar.h"
#include "km_conexiones.h"
#include "km_base.h"

void mock_crear_proceso(uint32_t pid, char* path);

int main(int argc, char *argv[]) {

    inicializar_kernel_memory();
    inicializar_estructuras();

    mock_crear_proceso(1,"./src/proceso_inicial");

    while (1) {
        int socket_cliente = esperar_cliente(socket_servidor);
        if (socket_cliente == -1) continue;

        pthread_t thread;
        int *socket_cliente_dinamico = (int*) malloc(sizeof(int));
        *socket_cliente_dinamico = socket_cliente;

        pthread_create(&thread, NULL, thread_atender_cliente, socket_cliente_dinamico);
        pthread_detach(thread);
    }

    //se libera memoria
    liberar_procesos();
    list_destroy_and_destroy_elements(memory_sticks, destruir_memory_stick);
    list_destroy_and_destroy_elements(t_hueco_de_memorias, free);
    log_destroy(logger);
    config_destroy(config);
    
    return 0;
}


//Dejo aca abajo comentado lo que habia antes de esta funcion.
//PRUEBA DE CREACION DEL PROCESO 1 (cuando se termine de usar comentarlo aunque igual no molesta xd, el .txt creo que tampoco) 
/* t_proceso* proceso1 = crear_proceso(1,"./src/proceso1.txt");
printf("Proceso creado: PID=%d, Path=%s, Instrucciones=%d\n", proceso1->pid, proceso1->path_instrucciones, list_size(proceso1->instrucciones));
*/

//PRUEBA DE CREACION DEL PROCESO 1 
//(cuando se termine de usar eliminar las llamadas a esta funcion)
// La extension TXT no es necesaria
void mock_crear_proceso(uint32_t pid, char* path) {
    t_proceso* proceso = crear_proceso(1,"src/proceso_inicial");
    printf("Proceso creado: PID=%d, Path=%s, Instrucciones=%d\n", proceso->pid, proceso->path_instrucciones, list_size(proceso->instrucciones));
}