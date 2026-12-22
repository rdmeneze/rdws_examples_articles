# Tirando o registro da placa

Exemplo da parte 4 da série "Diagnóstico de firmware em campo" (ainda não publicada). Parte do
[qual-firmware](../qual-firmware/), da parte 3, e tira o registro da placa:

- no boot seguinte a uma falha, a placa envia o registro pela serial, numa linha `@REG` com um JSON;
- um script no PC faz o papel do servidor. Ele guarda o registro num arquivo e só depois confirma,
  digitando `ack <boot>` no shell da placa;
- a placa só apaga o registro quando a confirmação chega. Sem ela, envia de novo, com esperas de
  5, 10, 20, 40 e 60 s;
- cada falha é identificada pelo dispositivo e pelo número do boot em que aconteceu. O contador de
  boots fica na flash, com o NVS. Assim o script reconhece uma duplicata.

**O canal não é seguro.** Não há autenticação nem criptografia. Qualquer um com acesso à serial lê
os registros, que expõem endereços e nomes do firmware, e pode confirmar um registro falso, que
seria apagado. Serve para mostrar o conceito.

| Arquivo | O que tem |
|---|---|
| [src/envio.c](src/envio.c) | A linha `@REG`, as novas tentativas e o comando `ack` |
| [src/armazenamento.c](src/armazenamento.c) | O NVS na partição `storage` e o contador de boots |
| [src/crash.c](src/crash.c) | O registro, agora com o boot da falha, e a confirmação que o apaga |
| [scripts/servidor.py](scripts/servidor.py) | O servidor no PC, que também serve de terminal |
| [boards/mps2_an385.overlay](boards/mps2_an385.overlay) | A flash simulada do QEMU, guardada numa faixa de RAM que sobrevive ao reset |

O resto (handler fatal, asserts, watchdog por thread, build ID e os comandos `falha ...`) é igual ao
do qual-firmware. O comando `apagar` saiu, porque quem apaga agora é a confirmação. Alvo:
NUCLEO-L432KC, com o Zephyr 4.4 (desenvolvimento) e o Zephyr SDK 1.0.

## Compilar e gravar

```sh
west build -p always -b nucleo_l432kc .
west flash --runner openocd
```

Se o ST-Link da placa tiver firmware J-Link, use `--runner jlink`. Cada build guarda o ELF em
`$TIRANDO_O_REGISTRO_ELFS/<build ID>/`, ou em `~/elfs/tirando-o-registro/<build ID>/` se a variável
não existir.

## O servidor

O script abre a serial da placa no lugar do terminal. Ele mostra o console e repassa o que for
digitado, então os comandos `falha ...` continuam funcionando por ele. Precisa do `pyserial`, que já
vem no ambiente Python do Zephyr.

```sh
scripts/servidor.py /dev/ttyACM0
```

Os registros ficam em `registros.jsonl`, uma linha por falha (`--arquivo` muda o nome). Com
`--modo`, o script provoca o que numa rede real acontece sem aviso:

| Modo | O que faz | O que se vê na placa |
|---|---|---|
| `confirma` (padrão) | Guarda e confirma | O registro é apagado logo no primeiro envio |
| `mudo` | Guarda e nunca confirma | A placa envia de novo depois de 5 s, 10 s, 20 s... |
| `perde-ack` | Guarda e não confirma na primeira vez | O segundo envio chega como duplicata, e o script confirma sem guardar de novo |

Um teste que mostra o registro sobrevivendo a um reset:

1. Rode o script com `--modo mudo` e provoque uma falha com `falha div0`.
2. Depois do primeiro envio, digite `kernel reboot`. O registro continua na RAM.
3. Pare o script e rode de novo sem `--modo`. No boot seguinte, o registro chega com o mesmo boot,
   o script o reconhece como duplicata e confirma.

## Testar sem placa

```sh
west build -p always -b mps2/an385 -d build-qemu .
scripts/teste_qemu.py build-qemu
scripts/servidor.py --qemu build-qemu/zephyr/zephyr.elf
```

O teste provoca as falhas e confere cada registro enviado, uma nova tentativa sem confirmação e o
registro apagado depois do `ack`. O `falha read` fica de fora, porque nessa máquina o endereço
existe. No QEMU, a flash simulada começa vazia a cada execução, e a contagem de boots volta a 1.
O QEMU não tem identificador de dispositivo, e o campo `dev` sai como `?`.
