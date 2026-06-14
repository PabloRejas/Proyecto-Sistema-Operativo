#include "km_inicializar.h"
#include "km_conexiones.h"
#include "km_base.h"
#include <errno.h>


void mock_crear_proceso(uint32_t pid, char* path);

int main(int argc, char *argv[]) {

   // Registra Ctrl+C para salir y liberar la memoria. Retorna puntero a la flag de control del loop.
    volatile sig_atomic_t* ejecutando = inicializar_señales();

    inicializar_kernel_memory();
    inicializar_estructuras();

   

    //valdrà 1 cuando el programa se ejecute, y se pondrà a 0 cuando se reciba la señal de Ctrl+C. En ese momento el while no iterarà mas y se procederà a liberar la memoria.
    while (*ejecutando) {       
    int socket_cliente = esperar_cliente(socket_servidor);
    
        // Si el socket_cliente es -1, puede ser por un error o porque se recibió SIGINT y se cerró el socket servidor para desbloquear el accept(). En ese caso, verificamos la flag de ejecución para decidir si salimos del loop o seguimos esperando clientes.
        if (socket_cliente == -1) {
        // Si ejecutando es 0, el -1 vino del close() en manejador_sigint,
            if (!*ejecutando) break;
       
        continue;
        }

        int* socket_cliente_dinamico = malloc(sizeof(int));
        *socket_cliente_dinamico = socket_cliente;

        pthread_t thread;
        if (pthread_create(&thread, NULL, thread_atender_cliente, socket_cliente_dinamico) != 0) {
            log_error(logger, "Error al crear thread para cliente");
            close(socket_cliente);
            free(socket_cliente_dinamico);
            continue;
        }
        pthread_detach(thread);
    }
    
    // Avisar a MS y Swap antes de liberar todo
    // Se hace aqui, fuera del signal handler, donde es seguro usar malloc y sockets
    avisar_bsod_a_modulos();
    
    //se libera memoria
    log_info(logger, "Cerrando Kernel Memory...");
    liberar_procesos();
    list_destroy_and_destroy_elements(memory_sticks, destruir_memory_stick);
    list_destroy_and_destroy_elements(t_hueco_de_memorias, free);
    if (bitmap_swap != NULL) bitarray_destroy(bitmap_swap);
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
    t_proceso* proceso = crear_proceso(1,"km_proceso1");
    printf("Proceso creado: PID=%d, Path=%s, Instrucciones=%d\n", proceso->pid, proceso->path_instrucciones, list_size(proceso->instrucciones));
}

