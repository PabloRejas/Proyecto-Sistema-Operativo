#!/bin/bash
# Arriba está el shebang, para indicarle al sistema que este código debe
# interpretarse como lenguaje bash

# Script para ejecutar todos los módulos a la vez desde la misma terminal
# (y que se puedan conectar entre ellos)

function ejecutar () {
    # El primer argumento de la función es el nombre del módulo
    modulo="$1"
    shift 1

    ejecutable="bin/$modulo"
    config="configs/$modulo.config"

    # Cambiar al directorio del módulo
    pushd "$modulo" > /dev/null

    # Ejecutar el módulo con sus parámetros de consola (en segundo plano gracias al &)
    "$ejecutable" "$config" "$@" &

    # Volver al directorio original
    popd > /dev/null
}

# Suena horrendo pero es lo que ocurre
function matar_hijos () {
    kill `pgrep --parent $$`
}

printf "\nCompilando todos los módulos...\n\n"

function error_de_compilacion {
    printf "\nHubo errores de compilación\n\n"
    exit 1
}

for modulo in cpu io kernel_memory kernel_scheduler memory_stick swap; do
    make -C "$modulo" || error_de_compilacion
done

printf "\nCompilación finalizada. Ejecutando...\n\n"

# Mata a todos los procesos hijos si el usuario presiona CTRL+C
trap 'echo CTRL+C detectado; matar_hijos' INT


# Ejecutar todos los módulos a la vez (en segundo plano gracias al & dentro de la función ejecutar).
ejecutar kernel_memory
# Luego esperar 1 segundo para "asegurarse" de que el módulo inició correctamente,
# ya que todos dependen de kernel_memory
sleep 0.5

# Y repetir...
ejecutar kernel_scheduler proceso_inicial.txt
sleep 0.5

ejecutar memory_stick 1024
sleep 0.5

# Se pueden agregar más cpus
ejecutar cpu 0
#ejecutar cpu 1

ejecutar io "STDIN" # Es case-insensitive (por ahora o tal vez por siempre)
ejecutar io "STDOUT"
ejecutar io "SLEEP"

ejecutar swap


# Esperar a que los módulos ejecutados en segundo plano finalicen
wait
