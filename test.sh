#!/bin/bash
# Arriba está el shebang, para indicarle al sistema que este código debe
# interpretarse como lenguaje bash

# Script para ejecutar todos los módulos a la vez desde la misma terminal
# (y que se puedan conectar entre ellos)

# Por defecto, se ejecuta solo 1 CPU. Se pueden agregar más CPUs ejecutando esto como:
#    N_CPUS=[número] ./test.sh [path proceso inicial]
#
# También se puede ejecutar cada módulo con valgrind:
#    VALGRIND_CMD='[linea de comandos de valgrind]' N_CPUS=[número] ./test.sh [...]

# Array de los procesos hijos que esta shell genera
declare -a procesos_hijos

# Un ID que permite separar dos instancias del mismo módulo en logs diferentes
ID_LOGFILE_VALGRIND=0

function ejecutar () {
    # El primer argumento de la función es el nombre del módulo
    modulo="$1"
    shift 1

    ejecutable="bin/$modulo"
    config="configs/$modulo.config"

    # Cambiar al directorio del módulo
    pushd "$modulo" > /dev/null

    # Ejecutar el módulo con sus parámetros de consola (en segundo plano gracias al &)
    if [[ ! -v VALGRIND_CMD ]] ; then
        "$ejecutable" "$config" "$@" &
    else
        # Si está definida la variable de entorno VALGRIND_CMD='valgrind [argumentos]',
        # se ejecutará valgrind :D
        #
        # Los logs del valgrind se guardan por separado y con un ID único en el nombre del archivo
        mkdir -p /tmp/sisops_valgrind_logs
        VALGRIND_LOG=/tmp/sisops_valgrind_logs/"$ID_LOGFILE_VALGRIND.$modulo".log
        ID_LOGFILE_VALGRIND=$((ID_LOGFILE_VALGRIND+1))
        $VALGRIND_CMD --log-file="$VALGRIND_LOG" "$ejecutable" "$config" "$@" &
    fi
    # Agregar el PID a la lista de procesos en segundo plano para poder
    # matarlos al finalizar el script
    procesos_hijos+=($!)

    # Volver al directorio original
    popd > /dev/null
}

# Suena horrendo pero es lo que ocurre
function matar_hijos () {
    # Pongo los PID en orden descendente para que finalicen "en LIFO" (así hay
    # menos logs de errores de desconexión)
    orden_inverso="$(printf "%s\n" "${procesos_hijos[@]}" | sort -nr)"

    for pid in $orden_inverso; do
        # -0 para detectar errores. 2>/dev/null para no imprimir los errores
        if kill -0 "$pid" 2>/dev/null; then
            kill "$pid"
            wait "$pid"
        fi
    done
}

function error_de_compilacion {
    printf "\nHubo errores de compilación\n\n"
    exit 1
}


printf "\nCompilando todos los módulos...\n\n"

make || error_de_compilacion

printf "\nCompilación finalizada. Ejecutando...\n\n"

# Mata a todos los procesos hijos si el usuario presiona CTRL+C o cierra algo
trap 'echo CTRL+C detectado; matar_hijos' INT TERM HUP


# Ejecutar todos los módulos a la vez (en segundo plano gracias al & dentro de la función ejecutar).
ejecutar kernel_memory
# Luego esperar 1 segundo para "asegurarse" de que el módulo inició correctamente,
# ya que todos dependen de kernel_memory
sleep 0.5

# Lee el primer parámetro de consola ($1)
if [[ $1 != "" ]] ; then
    SCRIPT="$1"
else
    # El script debe estar en ../plug-n-pray-pruebas (relativo a este repo)
    SCRIPT=MEMORIA_PRE_0.prc
fi

# Y repetir...
ejecutar kernel_scheduler "$SCRIPT"
#Agrego esto aca comentado porque localmente tengo las pruebas dentro de la carpeta del repositorio
#ejecutar kernel_scheduler ../plug-n-pray-pruebas/MEMORIA_PRE_0.prc

sleep 0.5

ejecutar memory_stick 4
ejecutar memory_stick 1024
sleep 0.5

# Ejecutar la cantidad de CPUs que se pidió
if [ ! -v N_CPUS ] ; then
    # Valor predeterminado
    N_CPUS=1
fi
for i in $(seq 0 $((N_CPUS-1)) ) ; do
    ejecutar cpu $i
done

ejecutar io "STDIN" # Es case-insensitive (por ahora o tal vez por siempre)
ejecutar io "STDOUT"
ejecutar io "SLEEP"

ejecutar swap


# Esperar a que los módulos ejecutados en segundo plano finalicen
wait
