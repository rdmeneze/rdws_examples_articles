#!/usr/bin/env python3
# Copyright (c) 2026 Rafael Dias
#
# SPDX-License-Identifier: MIT
"""Faz o papel do servidor: recebe os registros de falha pela serial e confirma.

    scripts/servidor.py /dev/ttyACM0
    scripts/servidor.py /dev/ttyACM0 --modo mudo
    scripts/servidor.py --qemu build-qemu/zephyr/zephyr.elf

Mostra tudo o que a placa escreve no console e repassa para ela o que for digitado aqui, como um
terminal. Cada linha "@REG {...}" é um registro. O script guarda o registro no arquivo, uma linha
JSON por falha, e só depois responde "ack <boot>". Um registro que já está no arquivo (mesmo
dispositivo e mesmo boot) não é guardado de novo, mas é confirmado outra vez. A exceção é o contador
de falhas perdidas: se ele subiu, o script guarda uma linha nova, e vale a última de cada falha.

Modos, para provocar o que numa rede real acontece sem aviso:
  confirma   guarda e confirma (o padrão)
  mudo       guarda e não confirma, como um servidor fora do ar depois de receber
  perde-ack  guarda e não confirma na primeira vez, como uma confirmação perdida no caminho

O canal não tem autenticação nem criptografia. Qualquer um na porta serial lê os registros e pode
confirmar um registro falso.
"""

import argparse
import json
import os
import re
import select
import subprocess
import sys
import time
from datetime import datetime, timezone

ANSI = re.compile(r"\x1b\[[0-9;?]*[A-Za-z]")
REGISTRO = re.compile(r"@REG (\{.*\})")


class Serial:
    def __init__(self, porta):
        import serial  # pyserial, que já vem com o ambiente do Zephyr

        self.s = serial.Serial(porta, 115200, timeout=0)

    def fileno(self):
        return self.s.fileno()

    def ler(self):
        return self.s.read(4096)

    def escrever(self, dados):
        self.s.write(dados)


class Qemu:
    def __init__(self, elf):
        self.p = subprocess.Popen(
            ["qemu-system-arm", "-M", "mps2-an385", "-nographic", "-monitor", "none",
             "-serial", "stdio", "-kernel", elf], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def fileno(self):
        return self.p.stdout.fileno()

    def ler(self):
        return os.read(self.fileno(), 4096)

    def escrever(self, dados):
        self.p.stdin.write(dados)
        self.p.stdin.flush()


def digitar(placa, texto):
    # O shell perde caracteres se eles chegam todos de uma vez
    for c in (texto + "\r").encode():
        placa.escrever(bytes([c]))
        time.sleep(0.005)


def carregar(arquivo):
    """As falhas que já estão no arquivo: (dispositivo, boot) -> falhas perdidas."""
    vistos = {}
    if os.path.exists(arquivo):
        with open(arquivo) as f:
            for linha in f:
                r = json.loads(linha)
                vistos[(r["dev"], r["boot"])] = r.get("perdidas", 0)
    return vistos


def guardar(arquivo, registro):
    registro = dict(registro, recebido=datetime.now(timezone.utc).isoformat(timespec="seconds"))
    with open(arquivo, "a") as f:
        f.write(json.dumps(registro, ensure_ascii=False) + "\n")
        f.flush()
        os.fsync(f.fileno())  # confirmar só o que já está no disco


def tratar(placa, texto, args, vistos, sem_ack):
    try:
        registro = json.loads(texto)
        chave = (registro["dev"], registro["boot"])
    except (ValueError, KeyError) as erro:
        print(f"[servidor] registro inválido, sem confirmação ({erro})", flush=True)
        return
    perdidas = registro.get("perdidas", 0)
    if chave not in vistos:
        guardar(args.arquivo, registro)
        print(f"[servidor] boot {chave[1]} guardado em {args.arquivo}", flush=True)
    elif perdidas > vistos[chave]:
        guardar(args.arquivo, registro)
        print(f"[servidor] boot {chave[1]} já guardado, perdidas agora {perdidas}", flush=True)
    else:
        print(f"[servidor] boot {chave[1]} já guardado, é uma duplicata", flush=True)
    vistos[chave] = max(perdidas, vistos.get(chave, 0))

    if args.modo == "mudo" or (args.modo == "perde-ack" and chave not in sem_ack):
        sem_ack.add(chave)
        print(f"[servidor] sem confirmação ({args.modo})", flush=True)
        return
    print(f"[servidor] confirmando o boot {chave[1]}", flush=True)
    digitar(placa, f"ack {chave[1]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("porta", nargs="?", help="porta serial da placa, como /dev/ttyACM0")
    parser.add_argument("--qemu", metavar="ELF", help="roda o firmware no QEMU no lugar da placa")
    parser.add_argument("--modo", choices=["confirma", "mudo", "perde-ack"], default="confirma")
    parser.add_argument("--arquivo", default="registros.jsonl", help="onde guardar os registros")
    args = parser.parse_args()
    if bool(args.porta) == bool(args.qemu):
        parser.error("informe a porta serial ou --qemu, um dos dois")

    placa = Qemu(args.qemu) if args.qemu else Serial(args.porta)
    vistos, sem_ack = carregar(args.arquivo), set()
    entrada, resto = [placa, sys.stdin], b""

    while True:
        prontos = select.select(entrada, [], [])[0]
        if sys.stdin in prontos:
            comando = sys.stdin.readline()
            if comando:
                digitar(placa, comando.rstrip("\n"))
            else:
                entrada.remove(sys.stdin)  # fim da entrada: só escuta
        if placa in prontos:
            dados = placa.ler()
            if not dados and args.qemu:
                break  # o QEMU terminou
            resto += dados
            *linhas, resto = resto.split(b"\n")
            for bruta in linhas:
                linha = ANSI.sub("", bruta.decode("utf-8", "replace")).replace("\r", "")
                print(linha, flush=True)
                m = REGISTRO.search(linha)
                if m:
                    tratar(placa, m.group(1), args, vistos, sem_ack)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
