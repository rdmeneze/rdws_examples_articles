/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "crash.h"
#include "falhas.h"
#include "watchdog.h"

/* No lugar de um sensor de verdade: trabalha, alimenta o próprio canal e dorme */
static void sensor(void *a, void *b, void *c)
{
	const int canal = watchdog_canal("sensor");

	for (;;) {
		if (atomic_get(&travar_sensor)) {
			k_sleep(K_FOREVER);
		}
		watchdog_alimentar(canal);
		k_sleep(K_SECONDS(1));
	}
}

/* Só começa quando main() liberar, com o watchdog já configurado */
K_THREAD_DEFINE(tid_sensor, 1024, sensor, NULL, NULL, NULL, K_PRIO_PREEMPT(7), 0, K_TICKS_FOREVER);

int main(void)
{
	crash_init();

	const int rc = watchdog_init();

	if (rc != 0) {
		printk("[BOOT] watchdog: erro %d\n", rc);
	}
	(void)k_thread_name_set(tid_sensor, "sensor");
	k_thread_start(tid_sensor);
	return 0;
}
