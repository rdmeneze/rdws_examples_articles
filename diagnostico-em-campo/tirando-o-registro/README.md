# Tirando o registro da placa

Exemplo da parte 4 da série "Diagnóstico de firmware em campo" (ainda não publicada). Parte do
[qual-firmware](../qual-firmware/), da parte 3, e tira o registro da placa:

- no boot seguinte a uma falha, a placa envia o registro pela serial, numa linha `@REG` com um JSON;
- um script no PC faz o papel do servidor. Ele guarda o registro num arquivo e só depois confirma,
  digitando `ack <boot>` no shell da placa;
- a placa só apaga o registro quando a confirmação chega. Sem ela, envia de novo, com esperas de
  5, 10, 20, 40 e 60 s;
- cada falha é identificada pelo dispositivo e pelo número do boot em que aconteceu. O contador de
  boots fica na flash, com o NVS. Assim o script reconhece uma duplicata;
- no boot seguinte à falha, antes de enviar, o registro é copiado da RAM para a flash. Assim ele
  sobrevive a uma queda de energia enquanto espera a confirmação. A RAM só é limpa depois que a
  flash aceitou a cópia;
- só um registro espera confirmação por vez. Uma falha nova nesse meio-tempo fica de fora, como na
  RAM ("a primeira falha vence"), mas sobe um contador de falhas perdidas, enviado junto;
- depois de 5 falhas seguidas, a placa está num boot loop. Cada boot espera antes de começar o
  trabalho (a thread do sensor), primeiro 10 s, depois 20, 40 e 60 s, o teto. O shell responde e o
  registro é enviado durante a espera, que é vigiada por um canal de watchdog próprio. Botão, queda
  de energia e reboot pedido não contam como falha, e 30 s no ar zeram a contagem. Num produto, os
  tempos seriam bem maiores, como 10 min de espera e 1 h de teto.

**O canal não é seguro.** Não há autenticação nem criptografia. Qualquer um com acesso à serial lê
os registros, que expõem endereços e nomes do firmware, e pode confirmar um registro falso, que
seria apagado. Serve para mostrar o conceito.

| Arquivo | O que tem |
|---|---|
| [src/envio.c](src/envio.c) | A linha `@REG`, as novas tentativas e o comando `ack` |
| [src/armazenamento.c](src/armazenamento.c) | O NVS na partição `storage`, o contador de boots e o registro que espera confirmação |
| [src/crash.c](src/crash.c) | O registro, agora com o boot da falha, a cópia para a flash e a confirmação que o apaga |
| [src/boot_loop.c](src/boot_loop.c) | A contagem de falhas seguidas e a espera antes do trabalho |
| [scripts/servidor.py](scripts/servidor.py) | O servidor no PC, que também serve de terminal |
| [boards/mps2_an385.overlay](boards/mps2_an385.overlay) | A flash simulada do QEMU, guardada numa faixa de RAM que sobrevive ao reset |

O resto (handler fatal, asserts, watchdog por thread, build ID e os comandos `falha ...`) é igual ao
do qual-firmware. O comando `apagar` saiu, porque quem apaga agora é a confirmação. O comando novo
`falha boot` faz a thread do sensor falhar logo ao começar, em todo boot, até `falha boot parar` ou
até a placa ser desligada. Alvo:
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

Um teste que mostra o registro sobrevivendo a uma queda de energia:

1. Rode o script com `--modo mudo` e provoque uma falha com `falha div0`. O boot seguinte mostra
   `registro copiado para a flash` e envia o registro, que fica sem confirmação.
2. Pare o script, tire o cabo USB da placa e ligue de novo.
3. Rode o script sem `--modo`. O boot mostra que o registro está na flash, esperando confirmação, e
   o envia de novo. O script o reconhece como duplicata e confirma.

E um que mostra uma falha perdida: com o script em `--modo mudo`, provoque uma falha e, depois do
primeiro envio, outra. O boot seguinte diz que a segunda ficou de fora, e o registro enviado continua
sendo o da primeira, agora com `"perdidas":1`.

E um boot loop: com o script em `--modo mudo`, digite `falha boot`. Os quatro boots seguintes falham
em menos de 1 s, sem tempo para enviar nada. O quinto diz `boot loop, 5 falhas seguidas` e espera
10 s, e durante a espera o registro da primeira falha sai, com `"perdidas":4`. Cada boot seguinte
espera o dobro. Para sair, rode o script sem `--modo` e digite `falha boot parar` durante uma espera.

## Testar sem placa

```sh
west build -p always -b mps2/an385 -d build-qemu .
scripts/teste_qemu.py build-qemu
scripts/servidor.py --qemu build-qemu/zephyr/zephyr.elf
```

O teste provoca as falhas e confere cada registro enviado, uma nova tentativa sem confirmação e o
registro apagado depois do `ack`. Depois confere um reboot com o registro só na flash, uma segunda
falha antes da confirmação da primeira e um boot loop. O `falha read` fica de fora, porque nessa máquina o endereço
existe. No QEMU, a flash simulada começa vazia a cada execução, e a contagem de boots volta a 1.
O QEMU não tem identificador de dispositivo, e o campo `dev` sai como `?`.
