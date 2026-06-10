#include "km_inicializar.h"
#include "km_conexiones.h"
#include "km_base.h"
#include <errno.h>


void mock_crear_proceso(uint32_t pid, char* path);

int main(int argc, char *argv[]) {

   
    inicializar_kernel_memory();
    inicializar_estructuras();

    // Registra Ctrl+C para salir y liberar la memoria. Retorna puntero a la flag de control del loop.
    volatile sig_atomic_t* ejecutando = inicializar_señales();

    mock_crear_proceso(1,"./src/proceso_inicial");

    //valdrà 1 cuando el programa se ejecute, y se pondrà a 0 cuando se reciba la señal de Ctrl+C. En ese momento el while no iterarà mas y se procederà a liberar la memoria.
    while (*ejecutando) {
        int socket_cliente = esperar_cliente(socket_servidor);
         if (socket_cliente == -1) {
            // EINTR significa que accept() fue interrumpido por una señal (Ctrl+C).
            // En ese caso *ejecutando ya es 0, el while no itera mas y caemos a la limpieza de memoria.
            // Cualquier otro error es transitorio, simplemente continuamos.
            if (errno == EINTR) break;
            continue;
        }

        pthread_t thread;
        int *socket_cliente_dinamico = (int*) malloc(sizeof(int));
        *socket_cliente_dinamico = socket_cliente;

        pthread_create(&thread, NULL, thread_atender_cliente, socket_cliente_dinamico);
        pthread_detach(thread);
    }

    //se libera memoria
    log_info(logger, "Cerrando Kernel Memory...");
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
    t_proceso* proceso = crear_proceso(1,"src/proceso1");
    printf("Proceso creado: PID=%d, Path=%s, Instrucciones=%d\n", proceso->pid, proceso->path_instrucciones, list_size(proceso->instrucciones));
}
    