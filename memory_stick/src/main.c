#include <utils/conexion.h>
#include "ms_base.h"
#include "ms_inicializar.h"
#include "ms_conexiones.h"

int main(int argc, char* argv[]) {


    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Tamaño]\n", *argv);
        exit(EXIT_FAILURE);
    }
    char *const config_path = argv[1];
    


    
    // Llamadas al código de Coni

     //Pablo: dejo comentarios explicando asi recuerdo bien que hace cada una 

   // Inicializo el Memory Stick, cargo la config y creo la estructura de configuracion del Memory Stick
    t_memory_stick_config *memory_stick = inicializar_memory_stick(config_path, argv[2]);

    //se inicia el servidor Memory Stick para atender a las CPUs que se conecten
    ms_iniciar_servidor(memory_stick);
    
    // Implemento la conexion contra el servidor Kernel Memory
    Paquete paquete;
    crear_paquete(&paquete,HANDSHAKE_MS);
    buffer_agregar_uint32(&paquete.payload, memory_stick->tamanio_stick);
    memory_stick->socket_cliente = conectar_modulo_con_paquete(&paquete,config,"KERNEL_MEMORY");
    
    log_info(logger, "## Conectado a Kernel Memory");

    
    

    //     | | no entiendo bien porque usar esta funcion en contra de la de conectar modulo ya que la veo repetitiva y mas fragmentada, solo es cliente de KM
    //     v v
    //ms_conectar_kernel_memory(memory_stick);


   

    while (1) {
        int socket_cliente = esperar_cliente(memory_stick->socket_servidor);
        if (socket_cliente == -1)
            continue;

        int *copia_socket_cliente = malloc(sizeof(int));
        *copia_socket_cliente = socket_cliente;

        pthread_t thread;
        pthread_create(&thread, NULL, atender_cliente, copia_socket_cliente);
        pthread_detach(thread);
    }
   
    config_destroy(config); // libera la memoria del config pq ya no se necesita
}
