/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef FALHAS_H_
#define FALHAS_H_

#include <zephyr/sys/atomic.h>

/* Ligado por "falha hang": a thread do sensor para de alimentar o watchdog */
extern atomic_t travar_sensor;

#endif
