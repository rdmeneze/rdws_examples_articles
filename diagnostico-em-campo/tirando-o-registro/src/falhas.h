/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef FALHAS_H_
#define FALHAS_H_

#include <zephyr/sys/atomic.h>

/* Como a thread do sensor vai travar. Ligado por "falha hang" e "falha laco" */
enum {
	SENSOR_NORMAL,
	SENSOR_ESPERA, /* bloqueada para sempre, como num deadlock */
	SENSOR_LACO,   /* presa num laço, como esperando um bit que nunca liga */
};
extern atomic_t travar_sensor;

#endif
