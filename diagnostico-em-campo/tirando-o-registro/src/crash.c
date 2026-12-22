/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include "crash.h"

#include <stdio.h>
#include <string.h>

#include <zephyr/app_version.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/fatal.h>
#include <zephyr/kernel.h>
#include <zephyr/linker/devicetree_regions.h>
#include <zephyr/linker/section_tags.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/reboot.h>

#include "armazenamento.h"
#include "build_id.h"
#include "emblib_crash_record.h"

/*
 * O registro, a build que o gravou e o boot em que a falha aconteceu, na faixa de RAM reservada no
 * devicetree. O endereço não muda de uma build para outra, então uma build nova acha o registro de
 * uma antiga. O magic e o CRC dizem se ele vale.
 */
static struct {
	uint8_t build[BUILD_ID_LEN];
	uint32_t boot;
	emblib_crash_record_t registro;
} caixa Z_GENERIC_SECTION(LINKER_DT_NODE_REGION_NAME(DT_NODELABEL(caixa_preta)));

/* O número deste boot, contado na flash. Com o dispositivo, identifica a falha */
static uint32_t boot_atual;

/*
 * A build e o boot vão antes, e só se não houver registro. O que valida o registro, o magic, vai por
 * último
 */
static void gravar(const emblib_crash_record_t *dados)
{
	if (emblib_crash_record_is_valid(&caixa.registro)) {
		return;
	}
	build_id_ler(caixa.build);
	caixa.boot = boot_atual;
	(void)emblib_crash_record_save(&caixa.registro, dados);
}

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
	gravar(&dados);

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
	gravar(&dados);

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
	gravar(&dados);
}

/*
 * A RAM perde o registro numa queda de energia, e o envio pode demorar. Por isso o registro vai para
 * a flash logo no boot seguinte, e nunca dentro do handler. A RAM só é limpa depois que a flash
 * aceitou: se a gravação falhar, o próximo boot tenta de novo.
 */
static void copiar_para_flash(void)
{
	struct crash_evento evento;

	if (armazenamento_ler_evento(&evento)) {
		/* Um reset entre a gravação e a limpeza da RAM deixa o mesmo registro nos dois lugares */
		if (evento.boot != caixa.boot) {
			evento.perdidas++;
			if (armazenamento_guardar_evento(&evento) != 0) {
				printk("[BOOT] flash: não consegui contar a falha perdida\n");
				return;
			}
			printk("[BOOT] o registro do boot %u ainda espera confirmação. Esta falha ficou de "
			       "fora (%u perdida%s)\n", evento.boot, evento.perdidas,
			       evento.perdidas > 1 ? "s" : "");
		}
	} else {
		memcpy(evento.build, caixa.build, BUILD_ID_LEN);
		evento.boot = caixa.boot;
		evento.perdidas = 0;
		evento.registro = caixa.registro;
		const int rc = armazenamento_guardar_evento(&evento);

		if (rc != 0) {
			printk("[BOOT] flash: erro %d, o registro fica na RAM\n", rc);
			return;
		}
		printk("[BOOT] registro copiado para a flash\n");
	}
	emblib_crash_record_clear(&caixa.registro);
}

bool crash_init(uint32_t boot)
{
	uint32_t causa = 0;
	uint8_t atual[BUILD_ID_LEN];
	char texto_atual[2 * BUILD_ID_LEN + 1];

	boot_atual = boot;
	build_id_ler(atual);
	build_id_texto(atual, texto_atual);
	printk("[BOOT] versão %s (%s), build %s, boot %u\n", APP_VERSION_STRING,
	       STRINGIFY(APP_BUILD_VERSION), texto_atual, boot);

	if (hwinfo_get_reset_cause(&causa) == 0) {
		/* Os flags se acumulam de um reset para o outro se ninguém limpar */
		(void)hwinfo_clear_reset_cause();
		printk("[BOOT] causa do reset: 0x%02x%s%s%s\n", causa,
		       (causa & RESET_PIN) ? " pino" : "",
		       (causa & RESET_SOFTWARE) ? " software" : "",
		       (causa & RESET_WATCHDOG) ? " watchdog" : "");
	}

	const bool watchdog = (causa & RESET_WATCHDOG) != 0;

	if (!emblib_crash_record_is_valid(&caixa.registro)) {
		struct crash_evento evento;

		if (armazenamento_ler_evento(&evento)) {
			printk("[BOOT] o registro do boot %u está na flash, esperando confirmação\n",
			       evento.boot);
		} else {
			printk("[BOOT] nenhuma falha registrada\n");
		}
		return watchdog;
	}

	/* Um registro antigo, que a flash não aceitou num boot anterior, não conta como falha agora */
	const bool falhou = watchdog || caixa.boot + 1 == boot;

	char texto[192];
	string_builder_t sb;

	sb_init(&sb, texto, sizeof(texto));
	(void)emblib_crash_record_format(&caixa.registro, &sb);
	printk("[BOOT] falha anterior, aos %u s: %s\n", caixa.registro.uptime_s, texto);

	char build[2 * BUILD_ID_LEN + 1];

	build_id_texto(caixa.build, build);
	printk("[BOOT] build da falha: %s%s, boot %u\n", build,
	       memcmp(caixa.build, atual, BUILD_ID_LEN) == 0 ? " (esta)" : " (outra build)",
	       caixa.boot);
	copiar_para_flash();
	return falhou;
}

bool crash_pendente(struct crash_evento *evento)
{
	return armazenamento_ler_evento(evento);
}

bool crash_confirmar(uint32_t boot)
{
	struct crash_evento evento;

	if (!armazenamento_ler_evento(&evento) || evento.boot != boot) {
		return false;
	}
	return armazenamento_apagar_evento() == 0;
}
