/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef WATCHDOG_H_
#define WATCHDOG_H_

int watchdog_init(void);

/* Cria o canal da thread. Devolve o identificador para watchdog_alimentar(), ou < 0 */
int watchdog_canal(const char *nome);

void watchdog_alimentar(int canal);

/* Remove o canal, quando a thread deixa de ser vigiada */
void watchdog_remover(int canal);

#endif
