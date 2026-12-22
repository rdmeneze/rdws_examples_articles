/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef CRASH_H_
#define CRASH_H_

#include <stdbool.h>
#include <stdint.h>

#include "build_id.h"
#include "emblib_crash_record.h"

/*
 * Uma falha pronta para enviar: o registro, a build que o gravou, o boot em que ela aconteceu e
 * quantas falhas vieram depois dela sem poder ser guardadas
 */
struct crash_evento {
	uint8_t build[BUILD_ID_LEN];
	uint32_t boot;
	uint32_t perdidas;
	emblib_crash_record_t registro;
};

/*
 * Mostra a causa do reset e o registro da falha anterior, se houver, e copia o registro da RAM para
 * a flash. Chamar depois de armazenamento_init(). Devolve true se o boot anterior terminou numa
 * falha: deixou um registro ou foi reiniciado pelo watchdog
 */
bool crash_init(uint32_t boot);

/* Lê o evento que espera confirmação, guardado na flash. false se não houver nenhum */
bool crash_pendente(struct crash_evento *evento);

/* Apaga o evento da flash, se ele for o do boot confirmado. false se não for */
bool crash_confirmar(uint32_t boot);

/* Chamada pelo watchdog. Grava quem parou de responder e onde a thread estava */
void crash_registrar_travamento(const char *canal, uint32_t pc, uint32_t lr);

#endif
