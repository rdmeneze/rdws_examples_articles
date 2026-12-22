#!/usr/bin/env python3
# Copyright (c) 2026 Rafael Dias
#
# SPDX-License-Identifier: MIT
"""Provoca cada falha no QEMU e confere o registro e a build lidos no boot seguinte.

    west build -p always -b mps2/an385 -d build-qemu .
    scripts/teste_qemu.py build-qemu

O "falha read" fica de fora: nesta máquina o endereço existe, e a leitura não falha. Depois de cada
falha, o script apaga o registro, porque o firmware só o apaga com o comando "apagar".
"""

import os
import re
import select
import shutil
import subprocess
import sys
import time

# comando -> o que o boot seguinte tem que mostrar. A build da falha tem que ser a que está rodando
ESTA = r" \| build da falha: [0-9a-f]{16} \(esta\)"
CASOS = [
    ("falha div0", r'falha anterior.*: FAULT pc=(?!00000000)\w+ .*"shell_uart"' + ESTA),
    ("falha assert", r'falha anterior.*: ASSERT pc=00000000 .*"falhas\.c:\d+ shell_uart"' + ESTA),
    ("falha stack", r'falha anterior.*: STACK_OVERFLOW pc=00000000 .*"recursiva"' + ESTA),
    ("falha hang", r'falha anterior.*: WATCHDOG pc=(?!00000000)\w+ .*"sensor"' + ESTA),
    ("falha laco", r'falha anterior.*: WATCHDOG pc=(?!00000000)\w+ .*"sensor"' + ESTA),
    ("falha irqlock", r"nenhuma falha registrada"),
    ("kernel reboot", r"nenhuma falha registrada"),
]


class Placa:
    def __init__(self, qemu, elf):
        self.p = subprocess.Popen(
            [qemu, "-M", "mps2-an385", "-nographic", "-monitor", "none", "-serial", "stdio",
             "-kernel", elf], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def ler_boot(self, limite_s):
        """Lê até a linha de resultado do próximo boot. Devolve '' se ela não vier."""
        texto, fim = "", time.time() + limite_s
        while time.time() < fim:
            if select.select([self.p.stdout], [], [], 0.1)[0]:
                texto += os.read(self.p.stdout.fileno(), 4096).decode("utf-8", "replace")
                m = re.search(r"\[BOOT\] nenhuma falha.*\n", texto)
                if m:
                    return m.group(0).strip()
                m = re.search(r"\[BOOT\] (falha anterior.*?)\n.*?\[BOOT\] (build da falha.*?)\n", texto,
                              re.DOTALL)
                if m:
                    return f"{m.group(1).strip()} | {m.group(2).strip()}"
        return ""

    def digitar(self, comando):
        time.sleep(0.5)  # o shell ainda está subindo
        for c in comando + "\r":
            self.p.stdin.write(c.encode())
            self.p.stdin.flush()
            time.sleep(0.01)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    qemu = shutil.which("qemu-system-arm")
    if not qemu:
        sys.exit("qemu-system-arm não encontrado no PATH")

    placa = Placa(qemu, os.path.join(sys.argv[1], "zephyr", "zephyr.elf"))
    erros = 0
    try:
        if "nenhuma falha" not in placa.ler_boot(10):
            sys.exit("ERRO: o primeiro boot deveria estar sem registro")
        for comando, esperado in CASOS:
            placa.digitar(comando)
            linha = placa.ler_boot(20)
            ok = re.search(esperado, linha) is not None
            erros += not ok
            print(f"{'ok  ' if ok else 'ERRO'} {comando:14} {linha or '(a placa não voltou)'}")
            if "falha anterior" in linha:
                placa.digitar("apagar")
    finally:
        placa.p.kill()
    sys.exit(1 if erros else 0)


if __name__ == "__main__":
    main()
