/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef CRASH_H_
#define CRASH_H_

#include <stdint.h>

/* Mostra a causa do reset e o registro da falha anterior, se houver, e o apaga */
void crash_init(void);

/* Apaga o registro, depois que ele foi entregue */
void crash_apagar(void);

/* Chamada pelo watchdog. Grava quem parou de responder e onde a thread estava */
void crash_registrar_travamento(const char *canal, uint32_t pc, uint32_t lr);

#endif
