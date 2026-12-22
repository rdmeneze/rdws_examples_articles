/*
 * Copyright (c) 2026 Rafael Dias
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * Comandos que provocam uma falha de cada tipo: "falha read", "falha stack"...
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/__assert.h>

#include "falhas.h"

/* O primeiro endereço depois da flash de 256 KB do STM32L432KC */
#define ENDERECO_INVALIDO 0x08040000u

atomic_t travar_sensor;

static int cmd_read(const struct shell *sh, size_t argc, char **argv)
{
	(void)*(volatile uint32_t *)ENDERECO_INVALIDO;
	return 0;
}

static int cmd_div0(const struct shell *sh, size_t argc, char **argv)
{
	/* Os dois volatile: com o numerador constante, o GCC troca a divisão por uma comparação */
	volatile int um = 1;
	volatile int zero = 0;

	shell_print(sh, "%d", um / zero);
	return 0;
}

static int cmd_assert(const struct shell *sh, size_t argc, char **argv)
{
	__ASSERT_NO_MSG(argc == 0);
	return 0;
}

K_THREAD_STACK_DEFINE(pilha_recursiva, 512);
static struct k_thread thread_recursiva;

static __noinline int descer(volatile int nivel)
{
	if (nivel == 0) {
		return 0;
	}
	/* A soma depois da chamada impede que o compilador troque a recursão por um laço */
	return descer(nivel - 1) + nivel;
}

static void recursiva(void *a, void *b, void *c)
{
	/* Não cabe em 512 bytes */
	(void)descer(1000);
}

static int cmd_stack(const struct shell *sh, size_t argc, char **argv)
{
	k_tid_t tid = k_thread_create(&thread_recursiva, pilha_recursiva,
				      K_THREAD_STACK_SIZEOF(pilha_recursiva), recursiva, NULL, NULL,
				      NULL, K_PRIO_PREEMPT(5), 0, K_FOREVER);

	(void)k_thread_name_set(tid, "recursiva");
	k_thread_start(tid);
	return 0;
}

static int cmd_hang(const struct shell *sh, size_t argc, char **argv)
{
	atomic_set(&travar_sensor, SENSOR_ESPERA);
	shell_print(sh, "a thread do sensor vai travar esperando");
	return 0;
}

static int cmd_laco(const struct shell *sh, size_t argc, char **argv)
{
	atomic_set(&travar_sensor, SENSOR_LACO);
	shell_print(sh, "a thread do sensor vai travar num laço");
	return 0;
}

static int cmd_irqlock(const struct shell *sh, size_t argc, char **argv)
{
	/* O timer do kernel para junto: só sobra o watchdog de hardware */
	(void)irq_lock();
	for (;;) {
	}
	return 0;
}

/*
 * "falha boot" arma uma falha que se repete em todo boot, logo que a thread do sensor começa. A marca
 * fica numa RAM que o boot não zera, com o complemento, e some com "falha boot parar" ou quando a
 * placa é desligada
 */
#define FALHA_NO_BOOT 0xB0071009u

static struct {
	uint32_t marca;
	uint32_t complemento;
} falha_no_boot __noinit;

static bool armada(void)
{
	return falha_no_boot.marca == FALHA_NO_BOOT && falha_no_boot.complemento == ~FALHA_NO_BOOT;
}

static void dividir_por_zero(void)
{
	volatile int um = 1;
	volatile int zero = 0;
	/* Sem guardar o resultado, o GCC descarta a divisão */
	volatile int resultado = um / zero;

	(void)resultado;
}

void falhas_no_boot(void)
{
	if (armada()) {
		/*
		 * Sem esta espera, a falha vem antes de o console mostrar o boot, e o reset descarta o
		 * que ainda não saiu. Ela ainda vem antes do envio do registro, que espera 500 ms
		 */
		k_msleep(200);
		dividir_por_zero();
	}
}

static int cmd_boot(const struct shell *sh, size_t argc, char **argv)
{
	if (argc > 1 && strcmp(argv[1], "parar") == 0) {
		falha_no_boot.marca = 0;
		shell_print(sh, "a falha no boot foi desarmada");
		return 0;
	}
	falha_no_boot.marca = FALHA_NO_BOOT;
	falha_no_boot.complemento = ~FALHA_NO_BOOT;
	shell_print(sh, "a thread do sensor vai falhar em todo boot");
	dividir_por_zero();
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_falha,
	SHELL_CMD(read, NULL, "Le um endereco que nao existe", cmd_read),
	SHELL_CMD(div0, NULL, "Divide por zero", cmd_div0),
	SHELL_CMD(assert, NULL, "Falha num __ASSERT()", cmd_assert),
	SHELL_CMD(stack, NULL, "Estoura a pilha de uma thread", cmd_stack),
	SHELL_CMD(hang, NULL, "Trava a thread do sensor numa espera", cmd_hang),
	SHELL_CMD(laco, NULL, "Trava a thread do sensor num laco", cmd_laco),
	SHELL_CMD(irqlock, NULL, "Trava o kernel inteiro", cmd_irqlock),
	SHELL_CMD_ARG(boot, NULL, "Falha em todo boot, ate \"falha boot parar\"", cmd_boot, 1, 1),
	SHELL_SUBCMD_SET_END);
SHELL_CMD_REGISTER(falha, &sub_falha, "Provoca uma falha", NULL);
