/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef ARMAZENAMENTO_H_
#define ARMAZENAMENTO_H_

#include <stdbool.h>
#include <stdint.h>

#include "crash.h"

/* Monta o NVS na partição storage da flash. Devolve 0 ou um erro negativo */
int armazenamento_init(void);

/* Soma um ao contador de boots, guardado na flash, e devolve o valor novo. 0 se não houver flash */
uint32_t armazenamento_contar_boot(void);

/* O evento que espera confirmação. Só há um: a primeira falha vence */
int armazenamento_guardar_evento(const struct crash_evento *evento);
bool armazenamento_ler_evento(struct crash_evento *evento);
int armazenamento_apagar_evento(void);

#endif
