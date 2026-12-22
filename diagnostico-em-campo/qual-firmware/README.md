# Qual firmware falhou?

Exemplo da parte 3 da série "Diagnóstico de firmware em campo" (ainda não publicada). Parte do
[caixa-preta](../caixa-preta/), das partes 1 e 2, e acrescenta o que falta para ler o registro de
uma falha com o ELF certo:

- o GNU build ID, um hash da imagem, gravado na flash e mostrado no boot;
- o registro numa faixa fixa da RAM, reservada no devicetree, junto com o build ID de quem o gravou.
  Assim uma build nova acha o registro de uma antiga e sabe que ele não é seu;
- um script que guarda cada `zephyr.elf` numa pasta com o build ID no nome.

O registro só é apagado pelo comando `apagar`, e não mais no boot. Sem isso, a troca de uma build
por outra, logo abaixo, não teria o que mostrar.

| Arquivo | O que tem |
|---|---|
| [src/build_id.c](src/build_id.c) e [src/build_id.ld](src/build_id.ld) | A nota do build ID na flash e a leitura em tempo de execução |
| [src/crash.c](src/crash.c) | O registro na faixa fixa, gravado depois do build ID, e a leitura no boot |
| [boards/nucleo_l432kc.overlay](boards/nucleo_l432kc.overlay) | O último 1 KB da RAM reservado para o registro (o QEMU tem um igual) |
| [scripts/guardar_elf.py](scripts/guardar_elf.py) | Chamado pelo CMake no fim de cada build |
| [CMakeLists.txt](CMakeLists.txt) | `--build-id=sha1`, a nota no RODATA e o `-ffile-prefix-map` da pasta de build |

O resto (handler fatal, asserts, watchdog por thread e os comandos `falha ...`) é igual ao do
caixa-preta. Alvo: NUCLEO-L432KC, com o Zephyr 4.4 (desenvolvimento) e o Zephyr SDK 1.0.

## Compilar e gravar

```sh
west build -p always -b nucleo_l432kc .
west flash --runner openocd
```

Se o ST-Link da placa tiver firmware J-Link, use `--runner jlink`. O console é a porta serial do
ST-Link, a 115200 baud. Cada build guarda o ELF em `$QUAL_FIRMWARE_ELFS/<build ID>/`, ou em
`~/elfs/qual-firmware/<build ID>/` se a variável não existir, com um `info.txt` ao lado.

## Uma falha lida por outra build

1. Grave a build A, provoque uma falha com `falha read` e veja o registro com `(esta)` no boot.
2. Mude qualquer coisa no código, como uma linha de log, compile e grave por cima, sem apagar.
3. A build B mostra o mesmo registro, agora com `(outra build)` e o build ID da A.
4. Para achar a linha, use o ELF da A, guardado pelo script:

```sh
arm-zephyr-eabi-addr2line -f -p -e ~/elfs/qual-firmware/<build ID da A>/zephyr.elf 0x<pc>
```

Com o ELF da B, o mesmo PC aponta para outra função. Nos testes, a gravação pelo J-Link não apagou o
registro: o gravador usa o começo da RAM, e o registro fica no fim. Com outro gravador, confira.

## O build ID repete?

Dois builds limpos do mesmo código, na mesma máquina, dão o mesmo build ID, mesmo em pastas de
build diferentes, graças ao `-ffile-prefix-map`. Uma pasta de fontes em outro lugar, outro compilador
ou outra versão do Zephyr dão outro hash.

A versão do boot vem do arquivo [VERSION](VERSION) e do `git describe` que o Zephyr roda ao
configurar. Ela não percebe mudanças que ainda não foram commitadas, e um build incremental mantém a
versão da última configuração. O build ID não tem esses problemas.

## Testar sem placa

```sh
west build -p always -b mps2/an385 -d build-qemu .
scripts/teste_qemu.py build-qemu
```

O script roda o firmware no QEMU, provoca as falhas e confere cada registro e o build que o gravou. O
`falha read` fica de fora, porque nessa máquina o endereço existe.
