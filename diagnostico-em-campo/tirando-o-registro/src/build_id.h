/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef BUILD_ID_H_
#define BUILD_ID_H_

#include <stdint.h>

/* Os primeiros bytes do GNU build ID, como um hash curto do git */
#define BUILD_ID_LEN 8

/* Copia o começo do build ID desta imagem. Sem a nota, devolve zeros */
void build_id_ler(uint8_t id[BUILD_ID_LEN]);

/* Escreve o id em hexadecimal, com 2 * BUILD_ID_LEN + 1 bytes */
void build_id_texto(const uint8_t id[BUILD_ID_LEN], char *texto);

#endif
