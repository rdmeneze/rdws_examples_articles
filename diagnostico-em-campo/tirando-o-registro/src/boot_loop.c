/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * Uma placa que falha logo depois de ligar reinicia sem parar. Ela não faz o seu trabalho, gasta a
 * flash a cada boot e pode nunca chegar a enviar o registro. Depois de LIMITE falhas seguidas, cada
 * boot espera antes de começar o trabalho, com esperas cada vez maiores. Enquanto isso, o shell
 * responde e o registro é enviado.
 *
 * Os tempos são curtos para a demonstração. Num produto, algo como 10 min de espera inicial, teto de
 * 1 h e 10 min no ar para zerar a contagem.
 */

#include "boot_loop.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include "watchdog.h"

#define LIMITE           5
#define ESPERA_INICIAL_S 10
#define ESPERA_MAXIMA_S  60
#define ESTAVEL_S        30

/*
 * As falhas seguidas, numa RAM que o boot não zera. O complemento separa uma contagem de verdade do
 * lixo que a RAM tem depois de ligar
 */
static struct {
	uint32_t seguidas;
	uint32_t complemento;
} contagem __noinit;

static uint32_t ler(void)
{
	return contagem.complemento == ~contagem.seguidas ? contagem.seguidas : 0;
}

static void escrever(uint32_t seguidas)
{
	contagem.seguidas = seguidas;
	contagem.complemento = ~seguidas;
}

static void zerar(struct k_work *trabalho)
{
	ARG_UNUSED(trabalho);
	escrever(0);
	printk("[BOOT] %u s no ar sem falha, contagem de falhas zerada\n", ESTAVEL_S);
}

static K_WORK_DELAYABLE_DEFINE(estavel, zerar);

/* LIMITE falhas: a espera inicial. Cada falha a mais dobra a espera, até o teto */
static uint32_t espera_s(uint32_t seguidas)
{
	uint32_t espera = ESPERA_INICIAL_S;

	for (uint32_t i = LIMITE; i < seguidas && espera < ESPERA_MAXIMA_S; i++) {
		espera *= 2;
	}
	return MIN(espera, ESPERA_MAXIMA_S);
}

void boot_loop_proteger(bool falhou)
{
	/* Botão, energia e reboot pedido não são falhas, e começam a contagem de novo */
	const uint32_t seguidas = falhou ? ler() + 1 : 0;

	escrever(seguidas);
	if (seguidas >= LIMITE) {
		const uint32_t espera = espera_s(seguidas);
		/* Sem canal nenhum, o task_wdt não liga o watchdog de hardware. A espera tem o seu */
		const int canal = watchdog_canal("boot_loop");

		printk("[BOOT] boot loop, %u falhas seguidas. O trabalho começa em %u s\n", seguidas,
		       espera);
		for (uint32_t s = 0; s < espera; s++) {
			watchdog_alimentar(canal);
			k_sleep(K_SECONDS(1));
		}
		watchdog_remover(canal);
		printk("[BOOT] fim da espera\n");
	} else if (seguidas > 0) {
		printk("[BOOT] falhas seguidas: %u de %u\n", seguidas, LIMITE);
	}

	/* A contagem só zera depois de um tempo com o trabalho rodando */
	k_work_schedule(&estavel, K_SECONDS(ESTAVEL_S));
}
