#include "swap_base.h"

uint32_t tamanio_total;
uint32_t tamanio_bloque;
FILE* archivo_swap;
pthread_mutex_t mutex_archivo_swap = PTHREAD_MUTEX_INITIALIZER;

void escribir_bloque(FILE* archivo, uint32_t bloque, void* info) {

    pthread_mutex_lock(&mutex_archivo_swap);
    //calculo la cantidad total de bloques disponibles en el swap
    uint32_t max_bloques = tamanio_total / tamanio_bloque;

    if (bloque >= max_bloques) {
        log_error(logger, "Bloque fuera de rango: %u", bloque);
        pthread_mutex_unlock(&mutex_archivo_swap);
        return;
    }  
    
    uint32_t offset = bloque * tamanio_bloque;
    
    //me posiciono en el offset desde el inicio
    if (fseek(archivo, offset, SEEK_SET) != 0) {
        log_error(logger, "Error en fseek");
        pthread_mutex_unlock(&mutex_archivo_swap);
        return;
    }
     //escribo el tamaño del bloque y lo guardo en el archivo

    if (fwrite(info, tamanio_bloque, 1, archivo) != 1) {
        log_error(logger, "Error escribiendo bloque %u", bloque);
        pthread_mutex_unlock(&mutex_archivo_swap);
        return;
    }

    fflush(archivo);

    log_info(logger, "## Escritura del bloque: %u", bloque);

    pthread_mutex_unlock(&mutex_archivo_swap);
}



void leer_bloque(FILE* archivo, uint32_t bloque, void* infoLeida) {

    pthread_mutex_lock(&mutex_archivo_swap);
    uint32_t max_bloques = tamanio_total / tamanio_bloque;

    if (bloque >= max_bloques) {
        log_error(logger, "Bloque fuera de rango: %u", bloque);
        pthread_mutex_unlock(&mutex_archivo_swap);
        return;
    }
    //el offset es la posicion inicial del bloque dentro del archivo 
    uint32_t offset = bloque * tamanio_bloque;
    
    //me posiciono en el offset desde el inicio
    if (fseek(archivo, offset, SEEK_SET) != 0) {
        log_error(logger, "Error en fseek");
        pthread_mutex_unlock(&mutex_archivo_swap);
        return;
    }
    //leo el tamaño del bloque y lo guardo en el buffer
    if (fread(infoLeida, tamanio_bloque, 1, archivo) != 1) {
        log_error(logger, "Error leyendo bloque %u", bloque);
        pthread_mutex_unlock(&mutex_archivo_swap);
        return;
    }

    log_info(logger, "## Lectura del bloque: %u", bloque);
    pthread_mutex_unlock(&mutex_archivo_swap);
}

   void atender_kernel_memory(int socket_kernel_memory){
    
    while(1)
    {
        Paquete paquete;

         if (!recibir_paquete(socket_kernel_memory, &paquete)) {
            // KM se desconecto, cerrar swap
            log_error(logger, "## KM desconectado — cerrando Swap");
            fclose(archivo_swap);
            log_destroy(logger);
            config_destroy(config);
            exit(0);
        }

        switch(paquete.operacion)
        {
            case ESCRIBIR_BLOQUE_SWAP:
            {
                uint32_t numero_bloque =buffer_leer_uint32(&paquete.payload);
                uint32_t cantidad_bytes = buffer_leer_uint32(&paquete.payload); // leer el tamaño real
                void* datos = calloc(1, tamanio_bloque); // calloc: el bloque va limpio si es parcial

                buffer_leer(&paquete.payload, datos, cantidad_bytes); // leer solo lo que mandaron

                escribir_bloque(archivo_swap, numero_bloque, datos);

                free(datos);

                Paquete respuesta;

                respuesta.operacion = OK_SWAP;

                crear_buffer(&respuesta.payload);

                log_debug(logger, "Antes de mandar OK_SWAP");
                enviar_paquete(socket_kernel_memory, &respuesta);

                destruir_buffer(&respuesta.payload);

                break;
            }

            case LEER_BLOQUE_SWAP:
            {
                uint32_t numero_bloque = buffer_leer_uint32(&paquete.payload);
                uint32_t cantidad_bytes = buffer_leer_uint32(&paquete.payload); // KM manda cuánto necesita
                
                void* datos = malloc(tamanio_bloque);

                leer_bloque(archivo_swap,numero_bloque,datos);

                Paquete respuesta;

                respuesta.operacion = OK_SWAP;

                crear_buffer(&respuesta.payload);

                buffer_agregar(&respuesta.payload, datos, cantidad_bytes); //  mandar solo lo pedido

                enviar_paquete(socket_kernel_memory,&respuesta);

                destruir_buffer(&respuesta.payload);

                free(datos);

                break;
            }
        case BSOD:
                log_error(logger, "## BSOD recibido — cerrando Swap");
                destruir_buffer(&paquete.payload);
                fclose(archivo_swap);
                log_destroy(logger);
                config_destroy(config);
                exit(0);

            default:

                log_warning(logger,"Operacion desconocida: %d",paquete.operacion);
                destruir_buffer(&paquete.payload);
                break;
        }

        destruir_buffer(&paquete.payload);
    }
}
