/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * Envia o registro de falha para o script do PC, pela serial do console, numa linha que começa com
 * "@REG". O script responde digitando "ack <boot>" no shell. O registro só é apagado quando essa
 * confirmação chega. Sem ela, a linha é enviada de novo, com esperas cada vez maiores.
 *
 * O canal não tem autenticação nem criptografia. Serve para mostrar o conceito, e não para um produto.
 */

#include "envio.h"

#include <stdio.h>
#include <stdlib.h>

#include <zephyr/drivers/hwinfo.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_uart.h>
#include <zephyr/sys/util.h>

#include "build_id.h"
#include "crash.h"

/* Espera pela confirmação: 5 s na primeira tentativa, dobrando até 60 s */
#define ESPERA_INICIAL_S 5
#define ESPERA_MAXIMA_S  60

/* O boot do evento que está sendo enviado, ou 0 se nenhum */
static atomic_t boot_em_envio;
static K_SEM_DEFINE(confirmado, 0, 1);

/* O texto vem de uma falha e vai dentro de um JSON: aspas, barras e controles viram '?' */
static void copiar_texto(char *destino, const char *origem, size_t tamanho)
{
	size_t i = 0;

	for (; i < tamanho - 1 && origem[i] != '\0'; i++) {
		const char c = origem[i];

		destino[i] = (c == '"' || c == '\\' || c < 0x20 || c > 0x7e) ? '?' : c;
	}
	destino[i] = '\0';
}

static void montar_linha(const struct crash_evento *ev, char *linha, size_t tamanho)
{
	uint8_t id[12];
	char dispositivo[2 * sizeof(id) + 1] = "?";
	char build[2 * BUILD_ID_LEN + 1];
	char msg[EMBLIB_CRASH_RECORD_MSG_LEN];
	const ssize_t n = hwinfo_get_device_id(id, sizeof(id));

	if (n > 0) {
		(void)bin2hex(id, n, dispositivo, sizeof(dispositivo));
	}
	build_id_texto(ev->build, build);
	copiar_texto(msg, ev->registro.msg, sizeof(msg));

	snprintf(linha, tamanho,
		 "{\"dev\":\"%s\",\"boot\":%u,\"build\":\"%s\",\"motivo\":\"%s\",\"pc\":\"%08X\","
		 "\"lr\":\"%08X\",\"up\":%u,\"msg\":\"%s\",\"perdidas\":%u}",
		 dispositivo, ev->boot, build, emblib_crash_reason_str(ev->registro.reason),
		 ev->registro.pc, ev->registro.lr, ev->registro.uptime_s, msg, ev->perdidas);
}

static void enviar(void *a, void *b, void *c)
{
	const struct shell *sh = shell_backend_uart_get_ptr();
	struct crash_evento ev;
	char linha[256];

	if (!crash_pendente(&ev)) {
		return;
	}
	montar_linha(&ev, linha, sizeof(linha));
	atomic_set(&boot_em_envio, ev.boot);

	/*
	 * Envia logo no boot, para o caso de a placa falhar de novo antes de um intervalo normal de envio.
	 * Só espera o shell subir, porque uma linha impressa antes dele se perderia
	 */
	k_sleep(K_MSEC(500));

	for (uint32_t espera = ESPERA_INICIAL_S;; espera = MIN(2 * espera, ESPERA_MAXIMA_S)) {
		shell_print(sh, "@REG %s", linha);
		if (k_sem_take(&confirmado, K_SECONDS(espera)) == 0) {
			break;
		}
		shell_print(sh, "[ENVIO] sem confirmação em %u s, vou enviar de novo", espera);
	}

	atomic_set(&boot_em_envio, 0);
	if (crash_confirmar(ev.boot)) {
		shell_print(sh, "[ENVIO] registro do boot %u confirmado e apagado", ev.boot);
	}
}

K_THREAD_DEFINE(tid_envio, 1536, enviar, NULL, NULL, NULL, K_PRIO_PREEMPT(10), 0, K_TICKS_FOREVER);

void envio_iniciar(void)
{
	(void)k_thread_name_set(tid_envio, "envio");
	k_thread_start(tid_envio);
}

/* "ack <boot>": o script confirma que guardou o registro daquele boot */
static int cmd_ack(const struct shell *sh, size_t argc, char **argv)
{
	const uint32_t boot = strtoul(argv[1], NULL, 10);
	const uint32_t esperado = atomic_get(&boot_em_envio);

	if (esperado == 0 || boot != esperado) {
		shell_print(sh, "ack ignorado: nenhum registro do boot %u em envio", boot);
		return 0;
	}
	k_sem_give(&confirmado);
	return 0;
}

SHELL_CMD_ARG_REGISTER(ack, NULL, "Confirma o registro de um boot: ack <boot>", cmd_ack, 2, 0);
