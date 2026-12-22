/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef ARMAZENAMENTO_H_
#define ARMAZENAMENTO_H_

#include <stdint.h>

/* Monta o NVS na partição storage da flash. Devolve 0 ou um erro negativo */
int armazenamento_init(void);

/* Soma um ao contador de boots, guardado na flash, e devolve o valor novo. 0 se não houver flash */
uint32_t armazenamento_contar_boot(void);

#endif
