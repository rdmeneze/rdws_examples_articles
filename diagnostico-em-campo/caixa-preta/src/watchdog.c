/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include "watchdog.h"

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/printk.h>
#include <zephyr/task_wdt/task_wdt.h>

#include "crash.h"

/* Curto, para a demonstração. Num firmware real, meça o pior trecho sem alimentar e dê folga */
#define LIMITE_MS 5000

/*
 * Roda na ISR do timer do kernel. Sem callback, o task_wdt chamaria sys_reboot(), e o boot seguinte
 * veria um reset por software, igual a um reboot pedido. Com o watchdog de hardware por baixo, basta
 * não devolver o controle: ele reseta, e a causa fica certa.
 */
static void expirou(int canal, void *nome)
{
	ARG_UNUSED(canal);

	crash_registrar_travamento(nome);
	LOG_PANIC();
	printk("[WDT] %s parou de responder\n", (const char *)nome);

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
	return task_wdt_add(LIMITE_MS, expirou, (void *)nome);
}

void watchdog_alimentar(int canal)
{
	if (canal >= 0) {
		(void)task_wdt_feed(canal);
	}
}
