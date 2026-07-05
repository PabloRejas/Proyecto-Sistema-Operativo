#!/bin/bash
# En principio es para poner la misma IP en todos los configs, pero en realidad
# puede cambiar cualquier otro parámetro xd

if [ $# != 2 ] ; then
    echo "Cambia la IP en todos los configs a la vez"
    echo "Uso:     $0 [CLAVE]             [VALOR]"
    echo "Ejemplo: $0 IP_KERNEL_SCHEDULER 10.10.10.4"
    exit 1
fi

CLAVE="$1"
IP="$2"
find -path './*/configs/*' -type f -name '*.config' -exec sed -i "s/\($CLAVE=\).*/\1$IP/" \{\} \;
