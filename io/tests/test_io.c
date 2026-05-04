#include <pthread.h>
#include "../src/io.h"
#include "../src/gestor_io.h"
#include <cspecs/cspec.h>

// Mock del Kernel Scheduler: 
// Acepta la  conexion
// Envia el paquete inyectado
// Verifica la respuesta
void *mock_kernel_scheduler(void *arg) {
    // Recibir el paquete inyectada desde el test
    Paquete *peticion = (Paquete *)arg; 
    
    int socket_servidor = iniciar_servidor("35002");
    int socket_cliente = esperar_cliente(socket_servidor);
    
    // Enviar la petición
    enviar_paquete(socket_cliente, peticion);
    
    // Esperar respuesta
    Paquete respuesta;
    recibir_paquete(socket_cliente, &respuesta);
    
    // Guardar op_code para la aserción
    op_code *resultado = malloc(sizeof(op_code));
    *resultado = respuesta.operacion;
    liberar_paquete(&respuesta);
    
    close(socket_cliente);
    close(socket_servidor);
    return resultado;
}

context(test_io_operaciones) {
    describe("Módulo IO - Integración con Kernel Scheduler") {
        
        before {
            // Se ejecuta antes de CADA 'it'. Ideal para inicializar globales.
            logger = log_create("test_io.log", "TEST", false, LOG_LEVEL_DEBUG);
        } end

        after {
            // Se ejecuta después de CADA 'it'. Limpieza de memoria.
            log_destroy(logger);
        } end

        it("responde IO_FINALIZADA al KS al procesar io_sleep") {
            // 1. Armar el paquete específico para este test
            Paquete peticion_sleep;
            crear_paquete(&peticion_sleep, SYSCALL_IO); 
            buffer_agregar_uint32(&peticion_sleep.payload, 1);     // PID
            buffer_agregar_uint32(&peticion_sleep.payload, 100);   // 100ms
            
            // 2. Iniciar el servidor mock inyectando la petición
            pthread_t hilo_mock;
            pthread_create(&hilo_mock, NULL, mock_kernel_scheduler, (void*)&peticion_sleep);
            
            usleep(50000); // Dar tiempo al servidor para levantar
            
            // 3. Simular el comportamiento del módulo IO
            socket_kernel_scheduler = crear_conexion("127.0.0.1", "35002");
            tipo_io = "SLEEP";
            ejecutar_io = io_sleep; // Asignación de tu puntero a función
            
            Paquete paquete_recibido;
            recibir_paquete(socket_kernel_scheduler, &paquete_recibido);
            io_sleep(&paquete_recibido);
            
            // 4. Limpieza del lado del cliente IO
            liberar_paquete(&paquete_recibido);
            liberar_paquete(&peticion_sleep); 
            
            // 5. Verificar la respuesta que capturó el mock
            void *retorno;
            pthread_join(hilo_mock, &retorno);
            op_code resultado = *(op_code*)retorno;
            free(retorno);

            should_int(resultado) be equal to(IO_FINALIZADA);
        } end

        it("responde IO_FINALIZADA al KS al procesar io_stdout") {
            // 1. Armar el paquete específico para este test
            Paquete peticion_stdout;
            crear_paquete(&peticion_stdout, SYSCALL_IO); 
            buffer_agregar_uint32(&peticion_stdout.payload, 1);     // PID
            buffer_agregar_string(&peticion_stdout.payload, "Test: STDOUT!");   // Cadena a imprimir

            // 2. Iniciar el servidor mock inyectando la petición
            pthread_t hilo_mock;
            pthread_create(&hilo_mock, NULL, mock_kernel_scheduler, (void*)&peticion_stdout);

            usleep(50000); // Dar tiempo al servidor para levantar

            // 3. Simular el comportamiento del módulo IO
            socket_kernel_scheduler = crear_conexion("127.0.0.1", "35002");
            tipo_io = "STDOUT";
            ejecutar_io = io_stdout; // Asignación de tu puntero a función

            Paquete paquete_recibido;
            recibir_paquete(socket_kernel_scheduler, &paquete_recibido);
            io_stdout(&paquete_recibido);

            // 4. Limpieza del lado del cliente IO
            liberar_paquete(&paquete_recibido);
            liberar_paquete(&peticion_stdout);

            // 5. Verificar la respuesta que capturó el mock
            void *retorno;
            pthread_join(hilo_mock, &retorno);
            op_code resultado = *(op_code*)retorno;
            free(retorno);

            should_int(resultado) be equal to(IO_FINALIZADA);
        } end

        it("responde IO_FINALIZADA al KS al procesar io_stdin") {
            // 1. Armar el paquete específico para este test
            Paquete peticion_stdin;
            crear_paquete(&peticion_stdin, SYSCALL_IO); 
            buffer_agregar_uint32(&peticion_stdin.payload, 1);     // PID
            buffer_agregar_uint32(&peticion_stdin.payload, 10);    // Cantidad de caracteres a leer
            
            // 2. Iniciar el servidor mock inyectando la petición
            pthread_t hilo_mock;
            pthread_create(&hilo_mock, NULL, mock_kernel_scheduler, (void*)&peticion_stdin);
            
            usleep(50000); // Dar tiempo al servidor para levantar
            
            // 3. Simular el comportamiento del módulo IO
            socket_kernel_scheduler = crear_conexion("127.0.0.1", "35002");
            tipo_io = "STDIN";
            ejecutar_io = io_stdin; // Asignación de tu puntero a función

            Paquete paquete_recibido;
            recibir_paquete(socket_kernel_scheduler, &paquete_recibido);
            io_stdin(&paquete_recibido);

            // 4. Limpieza del lado del cliente IO
            liberar_paquete(&paquete_recibido);
            liberar_paquete(&peticion_stdin);

            // 5. Verificar la respuesta que capturó el mock
            void *retorno;
            pthread_join(hilo_mock, &retorno);
            op_code resultado = *(op_code*)retorno;
            free(retorno);

            should_int(resultado) be equal to(IO_FINALIZADA);
        } end      
    } end
}