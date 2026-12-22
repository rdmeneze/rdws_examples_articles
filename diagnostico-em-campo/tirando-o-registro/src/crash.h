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

/* Uma falha pronta para enviar: o registro, a build que o gravou e o boot em que ela aconteceu */
struct crash_evento {
	uint8_t build[BUILD_ID_LEN];
	uint32_t boot;
	emblib_crash_record_t registro;
};

/* Mostra a causa do reset e o registro da falha anterior, se houver. Não apaga o registro */
void crash_init(uint32_t boot);

/* Copia o registro guardado. false se não houver nenhum */
bool crash_pendente(struct crash_evento *evento);

/* Apaga o registro, se ele for o do boot confirmado. false se não for */
bool crash_confirmar(uint32_t boot);

/* Chamada pelo watchdog. Grava quem parou de responder e onde a thread estava */
void crash_registrar_travamento(const char *canal, uint32_t pc, uint32_t lr);

#endif
