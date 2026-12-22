#!/usr/bin/env python3
# Copyright (c) 2026 Rafael Dias
#
# SPDX-License-Identifier: MIT
"""Provoca cada falha no QEMU e confere o registro enviado no boot seguinte.

    west build -p always -b mps2/an385 -d build-qemu .
    scripts/teste_qemu.py build-qemu

Depois de cada falha, o boot seguinte tem que mostrar o registro e enviá-lo numa linha "@REG". O
script confere os campos, confirma com "ack <boot>" e espera o registro ser apagado. Na primeira
falha, ele fica mudo uma vez, para conferir que a linha é enviada de novo.

O "falha read" fica de fora: nesta máquina o endereço existe, e a leitura não falha.
"""

import json
import os
import re
import select
import shutil
import subprocess
import sys
import time

# comando -> motivo e texto do registro enviado. None: o boot seguinte não tem registro
CASOS = [
    ("falha div0", "FAULT", r"shell_uart"),
    ("falha assert", "ASSERT", r"falhas\.c:\d+ shell_uart"),
    ("falha stack", "STACK_OVERFLOW", r"recursiva"),
    ("falha hang", "WATCHDOG", r"sensor"),
    ("falha laco", "WATCHDOG", r"sensor"),
    ("falha irqlock", None, None),
    ("kernel reboot", None, None),
]

ANSI = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")


class Placa:
    def __init__(self, qemu, elf):
        self.p = subprocess.Popen(
            [qemu, "-M", "mps2-an385", "-nographic", "-monitor", "none", "-serial", "stdio",
             "-kernel", elf], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.texto, self.resto = "", b""

    def esperar(self, padrao, limite_s):
        """Lê até achar o padrão e devolve o match, ou None se ele não vier a tempo."""
        fim = time.time() + limite_s
        while True:
            m = re.search(padrao, self.texto)
            if m:
                self.texto = self.texto[m.end():]
                return m
            if time.time() > fim:
                return None
            if select.select([self.p.stdout], [], [], 0.1)[0]:
                # Só linhas completas: uma sequência ANSI pode vir cortada entre duas leituras
                self.resto += os.read(self.p.stdout.fileno(), 4096)
                *linhas, self.resto = self.resto.split(b"\n")
                for linha in linhas:
                    texto = ANSI.sub("", linha.decode("utf-8", "replace")).replace("\r", "")
                    self.texto += texto + "\n"

    def digitar(self, comando):
        time.sleep(0.5)  # o shell ainda está subindo
        for c in comando + "\r":
            self.p.stdin.write(c.encode())
            self.p.stdin.flush()
            time.sleep(0.01)


def testar(placa, comando, motivo, texto, boot, mudo):
    """Provoca a falha e confere o boot seguinte. Devolve (erro ou '', número do boot seguinte)."""
    placa.digitar(comando)
    m = placa.esperar(r"\[BOOT\] versão .*, boot (\d+)\n", 20)
    if not m:
        return "a placa não voltou", boot
    proximo = int(m.group(1))
    if proximo != boot + 1:
        return f"boot {proximo}, esperava {boot + 1}", proximo

    if motivo is None:
        ok = placa.esperar(r"\[BOOT\] nenhuma falha registrada\n", 5)
        return ("" if ok else "deveria estar sem registro"), proximo

    m = placa.esperar(r"@REG (\{.*\})\n", 10)
    if not m:
        return "o registro não foi enviado", proximo
    r = json.loads(m.group(1))
    if r["motivo"] != motivo or r["boot"] != boot or not re.fullmatch(texto, r["msg"]):
        return f"registro errado: {m.group(1)}", proximo
    if mudo and not placa.esperar(r"@REG (\{.*\})\n", 10):
        return "sem confirmação, o registro não foi enviado de novo", proximo

    placa.digitar(f"ack {boot}")
    if not placa.esperar(rf"registro do boot {boot} confirmado e apagado\n", 5):
        return "o ack não apagou o registro", proximo
    return "", proximo


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    qemu = shutil.which("qemu-system-arm")
    if not qemu:
        sys.exit("qemu-system-arm não encontrado no PATH")

    placa = Placa(qemu, os.path.join(sys.argv[1], "zephyr", "zephyr.elf"))
    erros = 0
    try:
        m = placa.esperar(r"\[BOOT\] versão .*, boot (\d+)\n", 10)
        if not m or not placa.esperar(r"\[BOOT\] nenhuma falha registrada\n", 5):
            sys.exit("ERRO: o primeiro boot deveria estar sem registro")
        boot = int(m.group(1))
        for i, (comando, motivo, texto) in enumerate(CASOS):
            erro, proximo = testar(placa, comando, motivo, texto, boot, mudo=(i == 0))
            erros += bool(erro)
            print(f"{'ERRO' if erro else 'ok  '} {comando:14} boot {boot} {erro}")
            boot = proximo
    finally:
        placa.p.kill()
    sys.exit(1 if erros else 0)


if __name__ == "__main__":
    main()
