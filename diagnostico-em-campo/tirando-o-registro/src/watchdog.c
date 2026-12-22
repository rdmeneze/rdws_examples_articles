/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include "watchdog.h"

#include <cmsis_core.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/printk.h>
#include <zephyr/task_wdt/task_wdt.h>

#include "crash.h"

/* Curto, para a demonstração. Num firmware real, meça o pior trecho sem alimentar e dê folga */
#define LIMITE_MS 5000

/* Quem é a thread de cada canal, para achar o contexto dela quando o canal expirar */
static struct {
	const char *nome;
	k_tid_t thread;
} canais[CONFIG_TASK_WDT_CHANNELS];

/*
 * O contexto salvo da thread são os 8 registradores que o processador empilha, na ordem r0-r3, r12,
 * lr, pc e xpsr. Se ela é a thread interrompida pelo timer, estão no topo do PSP. Se outra thread
 * estava na CPU, foram empilhados na última troca de contexto, e o kernel guardou o PSP em
 * callee_saved. Isso é um detalhe do port do Cortex-M, e não uma API do Zephyr.
 */
BUILD_ASSERT(!IS_ENABLED(CONFIG_USE_SWITCH) && !IS_ENABLED(CONFIG_FPU),
	     "com USE_SWITCH ou FPU, o contexto salvo tem outro formato");

enum { CTX_LR = 5, CTX_PC = 6 };

static const uint32_t *contexto(k_tid_t thread)
{
	const uintptr_t sp = thread == k_current_get() ? __get_PSP() : thread->callee_saved.psp;
	const uintptr_t inicio = thread->stack_info.start;

	if (sp < inicio || sp + 8 * sizeof(uint32_t) > inicio + thread->stack_info.size) {
		return NULL;
	}
	return (const uint32_t *)sp;
}

/*
 * Roda na ISR do timer do kernel. Sem callback, o task_wdt chamaria sys_reboot(), e o boot seguinte
 * veria um reset por software, igual a um reboot pedido. Com o watchdog de hardware por baixo, basta
 * não devolver o controle: ele reseta, e a causa fica certa.
 */
static void expirou(int canal, void *dados)
{
	ARG_UNUSED(dados);
	const uint32_t *ctx = contexto(canais[canal].thread);
	const uint32_t pc = ctx != NULL ? ctx[CTX_PC] : 0;
	const uint32_t lr = ctx != NULL ? ctx[CTX_LR] : 0;

	crash_registrar_travamento(canais[canal].nome, pc, lr);
	LOG_PANIC();
	printk("[WDT] %s parou de responder\n", canais[canal].nome);

	(void)irq_lock();
	for (;;) {
	}
}

int watchdog_init(void)
{
	const struct device *hw = DEVICE_DT_GET_OR_NULL(DT_ALIAS(watchdog0));

	return task_wdt_init(hw != NULL && device_is_ready(hw) ? hw : NULL);
}

int watchdog_canal(const char *nome)
{
	const int canal = task_wdt_add(LIMITE_MS, expirou, NULL);

	if (canal >= 0) {
		canais[canal].nome = nome;
		canais[canal].thread = k_current_get();
	}
	return canal;
}

void watchdog_alimentar(int canal)
{
	if (canal >= 0) {
		(void)task_wdt_feed(canal);
	}
}

void watchdog_remover(int canal)
{
	if (canal >= 0) {
		(void)task_wdt_delete(canal);
	}
}
