/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef CRASH_H_
#define CRASH_H_

/* Mostra a causa do reset e o registro da falha anterior, se houver, e o apaga */
void crash_init(void);

/* Chamada pelo watchdog: grava quem parou de responder */
void crash_registrar_travamento(const char *canal);

#endif
