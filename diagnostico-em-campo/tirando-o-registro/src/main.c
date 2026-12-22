/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "armazenamento.h"
#include "boot_loop.h"
#include "crash.h"
#include "envio.h"
#include "falhas.h"
#include "watchdog.h"

/* Num sensor de verdade, seria a espera por um bit de "pronto" que nunca liga */
static __noinline void ler_sensor(void)
{
	while (atomic_get(&travar_sensor) == SENSOR_LACO) {
	}
}

/* No lugar de um sensor de verdade: trabalha, alimenta o próprio canal e dorme */
static void sensor(void *a, void *b, void *c)
{
	const int canal = watchdog_canal("sensor");

	falhas_no_boot();
	for (;;) {
		if (atomic_get(&travar_sensor) == SENSOR_ESPERA) {
			k_sleep(K_FOREVER);
		}
		ler_sensor();
		watchdog_alimentar(canal);
		k_sleep(K_SECONDS(1));
	}
}

/* Só começa quando main() liberar, com o watchdog já configurado */
K_THREAD_DEFINE(tid_sensor, 1024, sensor, NULL, NULL, NULL, K_PRIO_PREEMPT(7), 0, K_TICKS_FOREVER);

int main(void)
{
	const int erro = armazenamento_init();
	const bool falhou = crash_init(armazenamento_contar_boot());

	if (erro != 0) {
		printk("[BOOT] flash: erro %d, boots não são contados\n", erro);
	}

	const int rc = watchdog_init();

	if (rc != 0) {
		printk("[BOOT] watchdog: erro %d\n", rc);
	}

	/* O envio começa antes da espera do boot loop: é durante ela que o registro consegue sair */
	envio_iniciar();
	boot_loop_proteger(falhou);

	(void)k_thread_name_set(tid_sensor, "sensor");
	k_thread_start(tid_sensor);
	return 0;
}
