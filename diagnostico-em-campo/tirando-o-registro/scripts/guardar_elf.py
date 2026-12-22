#!/usr/bin/env python3
# Copyright (c) 2026 Rafael Dias
#
# SPDX-License-Identifier: MIT
"""Guarda o zephyr.elf numa pasta com o build ID no nome.

    scripts/guardar_elf.py build/zephyr/zephyr.elf

O CMake chama este script no fim de cada build. A pasta é $TIRANDO_O_REGISTRO_ELFS, ou
~/elfs/tirando-o-registro, e cada build fica em <pasta>/<build ID>/zephyr.elf. Os 16 primeiros
dígitos do build ID são os que o firmware mostra no boot. Se a cópia falhar, o build não falha.
"""

import os
import shutil
import subprocess
import sys
from datetime import datetime, timezone

from elftools.elf.elffile import ELFFile

# A nota começa com namesz, descsz e type, de 4 bytes cada, e o nome "GNU\0". Depois vem o hash
CABECALHO = 16
TAMANHO = 20


def ler_build_id(caminho):
    """Lê o build ID a partir do símbolo __build_id_inicio, definido em src/build_id.ld."""
    with open(caminho, "rb") as f:
        elf = ELFFile(f)
        simbolo = elf.get_section_by_name(".symtab").get_symbol_by_name("__build_id_inicio")[0]
        endereco = simbolo["st_value"] + CABECALHO
        for secao in elf.iter_sections():
            inicio = secao["sh_addr"]
            if secao["sh_type"] == "SHT_PROGBITS" and inicio <= endereco < inicio + secao["sh_size"]:
                return secao.data()[endereco - inicio:endereco - inicio + TAMANHO].hex()
    raise ValueError("nota do build ID não encontrada")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    elf = sys.argv[1]
    try:
        build_id = ler_build_id(elf)
        pasta = os.path.join(os.environ.get("TIRANDO_O_REGISTRO_ELFS",
                                            os.path.expanduser("~/elfs/tirando-o-registro")),
                             build_id[:16])
        os.makedirs(pasta, exist_ok=True)
        shutil.copy2(elf, os.path.join(pasta, "zephyr.elf"))
        fonte = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        git = subprocess.run(["git", "describe", "--always", "--dirty", "--tags"], cwd=fonte,
                             capture_output=True, text=True).stdout.strip()
        with open(os.path.join(pasta, "info.txt"), "w") as f:
            f.write(f"build_id {build_id}\ngit {git or '?'}\n"
                    f"data {datetime.now(timezone.utc).isoformat(timespec='seconds')}\n")
        print(f"guardar_elf: {build_id[:16]} em {pasta}")
    except Exception as erro:  # o build não deve falhar por causa da cópia
        print(f"guardar_elf: não guardei o ELF ({erro})")


if __name__ == "__main__":
    main()
