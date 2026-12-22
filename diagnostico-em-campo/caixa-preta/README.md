# A caixa-preta no Zephyr

Exemplo dos dois primeiros artigos da série "Diagnóstico de firmware em campo" (ainda não
publicados). Uma falha grava um registro na RAM, a placa reinicia sozinha, e o boot seguinte mostra
o que aconteceu. O registro é o `emblib_crash_record` da
[emb_lib](https://github.com/rdmeneze/emb_lib), o mesmo dos artigos
[Por que o meu firmware reiniciou?](https://embarcados.com.br/por-que-o-meu-firmware-reiniciou-diagnostico-de-hardfault-no-cortex-m/)
e [Asserts que sobrevivem ao reset](https://embarcados.com.br/asserts-que-sobrevivem-ao-reset/).
O CMake baixa a biblioteca na primeira configuração, então é preciso ter rede.

| Arquivo | O que tem |
|---|---|
| [src/crash.c](src/crash.c) | `k_sys_fatal_error_handler()` e `assert_post_action()`, que gravam o registro e reiniciam, e a leitura no boot |
| [src/watchdog.c](src/watchdog.c) | Um canal do `task_wdt` por thread, que registra quem travou e onde, e deixa o watchdog de hardware resetar |
| [src/falhas.c](src/falhas.c) | Os comandos do shell que provocam cada falha |
| [src/main.c](src/main.c) | Uma thread "sensor", que alimenta o próprio canal |

Alvo: NUCLEO-L432KC, onde todas as falhas abaixo foram testadas. Compilado com o Zephyr 4.4 (desenvolvimento) e o Zephyr SDK 1.0.

## Compilar e gravar

```sh
west build -p always -b nucleo_l432kc .
west flash --runner openocd
```

Se o ST-Link da placa tiver firmware J-Link, use `--runner jlink`. O console é a porta serial do
ST-Link, a 115200 baud:

```sh
picocom -b 115200 /dev/ttyACM0
```

## Provocar as falhas

| Comando | O que acontece | Registro no boot seguinte |
|---|---|---|
| `falha read` | Lê um endereço que não existe | `FAULT`, com PC e LR |
| `falha div0` | Divide por zero | `FAULT`, com PC e LR |
| `falha assert` | Falha num `__ASSERT()` | `ASSERT`, com arquivo, linha e thread |
| `falha stack` | Estoura a pilha de uma thread | `STACK_OVERFLOW`, com a thread e sem PC |
| `falha hang` | Trava a thread "sensor" numa espera, como num deadlock | `WATCHDOG`, com o canal e um PC dentro do kernel, depois de até 5 s |
| `falha laco` | Trava a thread "sensor" num laço | `WATCHDOG`, com o canal e o PC do laço, depois de até 5 s |
| `falha irqlock` | Trava o kernel inteiro | Nenhum: só o watchdog de hardware age |
| `kernel reboot` | Reinicia a pedido | Nenhum |

Para ir do PC à linha do código:

```sh
arm-zephyr-eabi-addr2line -f -p -e build/zephyr/zephyr.elf 0x<pc>
```

O PC do `WATCHDOG` vem do contexto que o kernel salvou na pilha da thread. É um detalhe do port do
Cortex-M, e não uma API do Zephyr. Por isso o [src/watchdog.c](src/watchdog.c) não compila com
`CONFIG_USE_SWITCH` ou com a FPU ligada, que mudam o formato desse contexto.

## Testar sem placa

```sh
west build -p always -b mps2/an385 -d build-qemu .
scripts/teste_qemu.py build-qemu
```

O script roda o firmware no QEMU, provoca as falhas e confere cada registro. O `falha read` fica de
fora, porque nessa máquina o endereço existe.
