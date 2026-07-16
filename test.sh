#!/bin/bash
# Arriba está el shebang, para indicarle al sistema que este código debe
# interpretarse como lenguaje bash

# Script para ejecutar todos los módulos a la vez desde la misma terminal
# (y que se puedan conectar entre ellos)

# ./test.sh --help
if [[ $1 == "--help" ]] ; then
    cat <<EOF
Uso: [variables de entorno] ./test.sh [path proceso inicial]

~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ VARIABLES DE ENTORNO ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

    Por defecto, se ejecuta solo 1 CPU. Se pueden agregar más CPUs ejecutando
    esto como:
       N_CPUS=[número] ./test.sh [path proceso inicial]

    También se puede ejecutar cada módulo con valgrind:
       VALGRIND_CMD='[linea de comandos de valgrind]' N_CPUS=[] ./test.sh [...]

    BUSCAR_CONFIG: abre el .config que contenga el string especificado en el
                   nombre de archivo. Si hay más de una coincidencia, se rompe
                   todo :P

    MEMORY_STICKS: lista separada por coma de los tamaños de cada memory stick.
                   La cantidad de elementos de esta lista indica la cantidad de
                   memory sticks que se van a ejecutar

    SALTEAR_STDIN: no se pueden ingresar datos en IO STDIN directamente desde
                   este script. Para eso está esta opción, que deja a cargo al
                   usuario para que ejecute el IO STDIN en otra consola

~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~ EJEMPLOS ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

    Para correr la prueba base:
        MEMORY_STICKS=256 N_CPUS=1 BUSCAR_CONFIG=base ./test.sh PLANI_PRE_0.prc

    "    "    "    "    " planificación corto plazo:
        MEMORY_STICKS=256 N_CPUS=1 BUSCAR_CONFIG=pcp ./test.sh PCP.prc

    "    "    "    "    " memoria:
        MEMORY_STICKS=16,32  N_CPUS=1 BUSCAR_CONFIG=mem ./test.sh PLANI_MEM.prc
        MEMORY_STICKS=64,128 N_CPUS=1 BUSCAR_CONFIG=mem ./test.sh PLANI_MEM.prc

    "    "    "    "    " planificación mediano plazo:
        MEMORY_STICKS=16,16  N_CPUS=1 BUSCAR_CONFIG=pmp ./test.sh PMP.prc
        MEMORY_STICKS=32,64  N_CPUS=1 BUSCAR_CONFIG=pmp ./test.sh PMP.prc

    "    "    "    "    " herencia de prioridades:
        MEMORY_STICKS=16,16  N_CPUS=1 BUSCAR_CONFIG=php ./test.sh PHP.prc

EOF
    exit 1
fi


# Array de los procesos hijos que esta shell genera
declare -a procesos_hijos

# Un ID que permite separar dos instancias del mismo módulo en logs diferentes
ID_LOGFILE_VALGRIND=0

function ejecutar () {
    # El primer argumento de la función es el nombre del módulo
    modulo="$1"
    shift 1

    ejecutable="bin/$modulo"
    config=""

    # Cambiar al directorio del módulo
    pushd "$modulo" > /dev/null

    if [[ -v BUSCAR_CONFIG ]] ; then
        # con grep -v excluyo al config que tenga el nombre del módulo
        # (lo agregué porque tuve problemas entre *mem*.config y kernel_memory.config)
        config="$(find configs -type f -name *$BUSCAR_CONFIG*.config | grep -v "$modulo")"
    fi
    if [[ $config == "" ]] ; then
        config="configs/$modulo.config"
    fi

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


if [[ -v VALGRIND_CMD ]] ; then
    SLEEP_TIME=6
else
    SLEEP_TIME=0.5
fi


# Ejecutar todos los módulos a la vez (en segundo plano gracias al & dentro de la función ejecutar).
ejecutar kernel_memory
# Luego esperar para "asegurarse" de que el módulo inició correctamente,
# ya que todos dependen de kernel_memory
sleep $SLEEP_TIME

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

sleep $SLEEP_TIME

if [[ ! -v MEMORY_STICKS ]] ; then
    MEMORY_STICKS=4,1024
fi
IFS=, read -r -a tamanios_memory_stick <<< "$MEMORY_STICKS"

for tamanio in "${tamanios_memory_stick[@]}"
do
    ejecutar memory_stick $tamanio
done
sleep $SLEEP_TIME

# Los nombres de IO distinguen mayúsculas
if [ -v SALTEAR_STDIN ] ; then
    printf "\nPRESIONA ENTER CUANDO YA ESTÉ EJECUTANDO EL MÓDULO IO STDIN\n"
    read
else
    ejecutar io "STDIN"
fi
ejecutar io "STDOUT"
ejecutar io "SLEEP"

ejecutar swap

# Ejecutar la cantidad de CPUs que se pidió
if [ ! -v N_CPUS ] ; then
    # Valor predeterminado
    N_CPUS=1
fi
for i in $(seq 0 $((N_CPUS-1)) ) ; do
    ejecutar cpu $i
done

# Esperar a que los módulos ejecutados en segundo plano finalicen
wait
