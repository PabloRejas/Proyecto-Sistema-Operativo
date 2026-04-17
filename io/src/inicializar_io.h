#pragma once

#include "gestor_io.h"

/**
    * @brief Inicializa el modulo de entrada/salida. 
    * Aca va una descripcion... si la tuviera
    * @param void
    * @return void
    * @note Esta funcion debe ser llamada antes de cualquier otra funcion del modulo de entrada/salida
    * @warning Aca va una advertencia... si la tuviera
    * @see Aca va una referencia... si la tuviera
*/
void inicializar_io();

/**
 * @brief Inicializa el logger del modulo de entrada/salida.
 * @param void
 * @return void
 * @note Esta funcion debe ser llamada antes de cualquier otra funcion del modulo de entrada/salida
 * @warning Aca va una advertencia... si la tuviera
 * @see Aca va una referencia... si la tuviera
 */
void inicializar_logs();

/**
 * @brief Inicializa la configuracion del modulo de entrada/salida.
 * @param void
 * @return void
 * @note Esta funcion debe ser llamada antes de cualquier otra funcion del modulo de entrada/salida
 * @warning Aca va una advertencia... si la tuviera
 * @see Aca va una referencia... si la tuviera
 */
void inicializar_config();