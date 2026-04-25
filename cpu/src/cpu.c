#include "cpu.h"
#include "set_instrucciones.h"

CPU cpu = {};

void inicializar_cpu(int argc, char **argv) {

    // Leer argumentos de consola
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [Archivo Config] [Identificador]\n", *argv);
        exit(EXIT_FAILURE);
    }
    cpu.config = iniciar_config(argv[1]);
    cpu.identificador = strtoul(argv[2], NULL, 10);

    // Definir los nombres de los archivos de logs
    const char *log_dir = "logs";
    char log_file[128], log_name[128];
    snprintf(log_file, sizeof(log_file), "%s/cpu%u.log", log_dir, cpu.identificador);
    snprintf(log_name, sizeof(log_name), "cpu%u", cpu.identificador);

    // Para organizar los múltiples archivos log de CPU en un único directorio
    crear_directorio(log_dir);

    iniciar_logger(log_file, log_name, cpu.config);
}

//enviar el ID de la cpu 
void enviar_id_cpu(int socket, int id_cpu) {
    send(socket, &id_cpu, sizeof(int), 0);
}



// WIP
void cpu_decode_execute(char *instruccion_completa) {
    // Separo el string en tokens
    char **tokens = string_split(instruccion_completa, " ");

    const char *mnemonico = tokens[0];

    // Decode (buscar una instrucción dentro del set que coincida)
    // Una búsqueda secuencial de toda la vida xD
    for(unsigned i = 0; i < cantidad_instrucciones; i++) {
        if (!strcmp(mnemonico, set_instrucciones[i].mnemonico)) {
            char **argumentos = tokens+1;

            // Execute

            // TODO: hacerlo bien xD
            log_info(logger, "## PID: <PID> - Ejecutando: %s - %s %s",
                    mnemonico,
                    argumentos[0],
                    argumentos[1]
                    );

            // set_instrucciones es una tabla que asocia el string de la
            // instrucción con una función para ejecutarla.
            (set_instrucciones[i].funcion)(argumentos);
            break;
        }

    }
    string_array_destroy(tokens);

    cpu.registros.pc++;
}
