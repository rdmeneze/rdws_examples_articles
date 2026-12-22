/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include "crash.h"

#include <stdio.h>
#include <string.h>

#include <zephyr/drivers/hwinfo.h>
#include <zephyr/fatal.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/reboot.h>

#include "emblib_crash_record.h"

/* Fora da .bss: o conteúdo sobrevive ao reset, e o magic e o CRC dizem se ele vale */
static __noinit emblib_crash_record_t registro;

static void copiar_msg(emblib_crash_record_t *dados, const char *texto)
{
	if (texto != NULL) {
		strncpy(dados->msg, texto, sizeof(dados->msg) - 1);
	}
}

/*
 * Substitui a versão __weak do kernel, que para a placa. Quando ela roda, o Zephyr já leu e limpou
 * o CFSR: a causa vem em reason (K_ERR_*), e o BFAR e o MMFAR não valem mais.
 */
void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
	emblib_crash_record_t dados = {
		.reason = reason == K_ERR_STACK_CHK_FAIL ? EMBLIB_CRASH_STACK_OVERFLOW
							 : EMBLIB_CRASH_FAULT,
		.fault_status = reason,
		.uptime_s = k_uptime_seconds(),
	};

	/*
	 * No estouro de pilha, o núcleo também falha ao empilhar o frame, e nada garante o conteúdo do
	 * esf. Na NUCLEO-L432KC o PC veio certo e o LR não; no QEMU, nenhum dos dois. Um PC errado é
	 * pior que nenhum: aqui quem localiza é o nome da thread.
	 */
	if (esf != NULL && reason != K_ERR_STACK_CHK_FAIL) {
		dados.pc = esf->basic.pc;
		dados.lr = esf->basic.lr;
		dados.psr = esf->basic.xpsr;
	}
	copiar_msg(&dados, k_thread_name_get(k_current_get()));
	(void)emblib_crash_record_save(&registro, &dados);

	LOG_PANIC();
	sys_reboot(SYS_REBOOT_WARM);
	CODE_UNREACHABLE;
}

/*
 * Também __weak: todo __ASSERT() que falha termina aqui. Não há frame de exceção, então o LR leva
 * quem chamou, e a mensagem leva o arquivo e a linha.
 */
void assert_post_action(const char *file, unsigned int line)
{
	const char *nome = strrchr(file, '/');
	emblib_crash_record_t dados = {
		.reason = EMBLIB_CRASH_ASSERT,
		.lr = (uint32_t)__builtin_return_address(0),
		.uptime_s = k_uptime_seconds(),
	};

	snprintk(dados.msg, sizeof(dados.msg), "%s:%u %s", nome != NULL ? nome + 1 : file, line,
		 k_thread_name_get(k_current_get()));
	(void)emblib_crash_record_save(&registro, &dados);

	/* O handler fatal não troca este registro: a primeira falha vence */
	k_panic();
}

void crash_registrar_travamento(const char *canal, uint32_t pc, uint32_t lr)
{
	emblib_crash_record_t dados = {
		.reason = EMBLIB_CRASH_WATCHDOG,
		.pc = pc,
		.lr = lr,
		.uptime_s = k_uptime_seconds(),
	};

	copiar_msg(&dados, canal);
	(void)emblib_crash_record_save(&registro, &dados);
}

void crash_init(void)
{
	uint32_t causa;

	if (hwinfo_get_reset_cause(&causa) == 0) {
		/* Os flags se acumulam de um reset para o outro se ninguém limpar */
		(void)hwinfo_clear_reset_cause();
		printk("[BOOT] causa do reset: 0x%02x%s%s%s\n", causa,
		       (causa & RESET_PIN) ? " pino" : "",
		       (causa & RESET_SOFTWARE) ? " software" : "",
		       (causa & RESET_WATCHDOG) ? " watchdog" : "");
	}

	if (!emblib_crash_record_is_valid(&registro)) {
		printk("[BOOT] nenhuma falha registrada\n");
		return;
	}

	char texto[192];
	string_builder_t sb;

	sb_init(&sb, texto, sizeof(texto));
	(void)emblib_crash_record_format(&registro, &sb);
	printk("[BOOT] falha anterior, aos %u s: %s\n", registro.uptime_s, texto);
	emblib_crash_record_clear(&registro);
}
