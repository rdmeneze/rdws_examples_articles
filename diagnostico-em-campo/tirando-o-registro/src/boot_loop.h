/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef BOOT_LOOP_H_
#define BOOT_LOOP_H_

#include <stdbool.h>

/*
 * Conta as falhas seguidas e, num boot loop, espera antes de deixar o trabalho começar. O shell e o
 * envio do registro continuam rodando durante a espera. falhou vem de crash_init()
 */
void boot_loop_proteger(bool falhou);

#endif
