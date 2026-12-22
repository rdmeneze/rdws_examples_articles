/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include "build_id.h"

#include <string.h>

#include <zephyr/sys/util.h>

/* Definidos em build_id.ld */
extern const uint8_t __build_id_inicio[];
extern const uint8_t __build_id_fim[];

/* A nota começa com namesz, descsz e type, de 4 bytes cada, e o nome "GNU\0". Depois vem o hash */
#define CABECALHO 16

void build_id_ler(uint8_t id[BUILD_ID_LEN])
{
	if (__build_id_fim - __build_id_inicio < CABECALHO + BUILD_ID_LEN) {
		memset(id, 0, BUILD_ID_LEN);
		return;
	}
	memcpy(id, __build_id_inicio + CABECALHO, BUILD_ID_LEN);
}

void build_id_texto(const uint8_t id[BUILD_ID_LEN], char *texto)
{
	(void)bin2hex(id, BUILD_ID_LEN, texto, 2 * BUILD_ID_LEN + 1);
}
