#!/usr/bin/env python3
"""Compila o aplicativo e/ou o bootloader do GameSir G5 no seu computador.

Windows, Linux e macOS. Nao baixa nada: voce aponta onde estao o
nRF5 SDK 15.3.0 e a GNU Arm Embedded Toolchain 10.3-2021.10 ja instalados
(veja docs/FERRAMENTAS.md para onde baixar cada um).

Exemplos:
    python tools/g5_build.py --check --sdk C:/nRF5_SDK_15.3.0 --toolchain C:/gcc-arm
    python tools/g5_build.py app --sdk ~/nRF5_SDK_15.3.0 --toolchain ~/gcc-arm
    python tools/g5_build.py bootloader --sdk ... --toolchain ...
    python tools/g5_build.py app --sdk ... --toolchain ... \
        --dfu-zip saida/g5_app_dfu.zip --key-file minha_chave_privada.pem \
        --app-version 42

A chave privada e sua e fica no seu computador: este script so a passa
para o nrfutil, nunca a copia para o repositorio.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
ALVOS = {
    "app": ("app", "examples/ble_peripheral/ble_app_g5",
            "pca10040/s132/armgcc", "nrf52832_xxaa"),
    "bootloader": ("bootloader", "examples/dfu/bootloader_g5_livre",
                   "pca10040_ble/armgcc", "nrf52832_xxaa_s132"),
}


def achar_executavel(nome, candidatos=()):
    achado = shutil.which(nome)
    if achado:
        return pathlib.Path(achado)
    for c in candidatos:
        p = pathlib.Path(os.path.expandvars(str(c)))
        if p.exists():
            return p
    return None


def localizar_make():
    candidatos = []
    if os.name == "nt":
        candidatos = [r"C:\Program Files (x86)\GnuWin32\bin\make.exe",
                      r"C:\msys64\usr\bin\make.exe",
                      r"C:\ProgramData\chocolatey\bin\make.exe"]
    return achar_executavel("make", candidatos)


def localizar_gcc(toolchain):
    if toolchain:
        base = pathlib.Path(toolchain)
        for rel in ("bin/arm-none-eabi-gcc", "bin/arm-none-eabi-gcc.exe",
                    "arm-none-eabi-gcc", "arm-none-eabi-gcc.exe"):
            if (base / rel).exists():
                return base / rel
    return achar_executavel("arm-none-eabi-gcc")


def versao(exe, args=("--version",)):
    try:
        r = subprocess.run([str(exe)] + list(args), capture_output=True,
                           text=True, timeout=20)
        linha = (r.stdout or r.stderr).strip().splitlines()
        return linha[0] if linha else "?"
    except Exception as e:
        return "erro: %s" % e


def conferir(args):
    problemas = []
    sdk = pathlib.Path(args.sdk) if args.sdk else None
    if not sdk or not (sdk / "components").is_dir():
        problemas.append("SDK nao encontrado (use --sdk CAMINHO_DO_nRF5_SDK_15.3.0)")
    else:
        print("SDK:", sdk)
        sd = sdk / "components/softdevice/s132/hex"
        print("SoftDevice S132:", "ok" if sd.is_dir() else "NAO achei a pasta hex")
        if not sd.is_dir():
            problemas.append("SoftDevice S132 nao encontrado dentro do SDK")
        uecc = list((sdk / "external/micro-ecc").rglob("micro_ecc_lib_nrf52.a")) \
            if (sdk / "external/micro-ecc").is_dir() else []
        print("micro-ecc compilado:", uecc[0] if uecc else
              "NAO (necessario so para o bootloader; veja docs/FERRAMENTAS.md)")
    gcc = localizar_gcc(args.toolchain)
    if not gcc:
        problemas.append("arm-none-eabi-gcc nao encontrado (use --toolchain CAMINHO)")
    else:
        print("gcc:", gcc, "-", versao(gcc))
    make = localizar_make()
    if not make:
        problemas.append("make nao encontrado no PATH")
    else:
        print("make:", make, "-", versao(make))
    nrfutil = achar_executavel("nrfutil")
    print("nrfutil:", nrfutil if nrfutil else
          "nao encontrado (necessario para pacote DFU/settings)")
    for p in problemas:
        print("PROBLEMA:", p)
    return problemas, sdk, gcc, make


def preparar_sdk(sdk, gcc):
    """Aponta Makefile.posix/Makefile.windows do SDK para a toolchain."""
    nome = "Makefile.windows" if os.name == "nt" else "Makefile.posix"
    arq = sdk / "components/toolchain/gcc" / nome
    if not arq.exists():
        print("aviso: nao achei", arq)
        return
    raiz_gcc = str(gcc.parent).replace("\\", "/") + "/"
    texto = arq.read_text(encoding="utf-8", errors="ignore")
    linhas, trocou = [], False
    for linha in texto.splitlines():
        if linha.startswith("GNU_INSTALL_ROOT"):
            linhas.append("GNU_INSTALL_ROOT ?= " + raiz_gcc)
            trocou = True
        else:
            linhas.append(linha)
    if not trocou:
        linhas.insert(0, "GNU_INSTALL_ROOT ?= " + raiz_gcc)
    novo = "\n".join(linhas) + "\n"
    if novo != texto:
        arq.write_text(novo, encoding="utf-8")
        print("SDK apontado para a toolchain em", arq)


def compilar(alvo, sdk, make, saida):
    origem_rel, destino_rel, make_rel, base_nome = ALVOS[alvo]
    origem = RAIZ / origem_rel
    destino = sdk / destino_rel
    print("copiando", origem, "->", destino, flush=True)
    shutil.copytree(origem, destino, dirs_exist_ok=True)
    pasta_make = destino / make_rel
    print("compilando", alvo, "em", pasta_make, flush=True)
    r = subprocess.run([str(make), "-C", str(pasta_make)])
    if r.returncode != 0:
        raise SystemExit("build do %s falhou (codigo %d); veja o log acima"
                         % (alvo, r.returncode))
    build = pasta_make / "_build"
    hexf = build / (base_nome + ".hex")
    if not hexf.exists():
        raise SystemExit("build terminou mas nao achei " + str(hexf))
    saida.mkdir(parents=True, exist_ok=True)
    for ext in (".hex", ".bin", ".out"):
        f = build / (base_nome + ext)
        if f.exists():
            shutil.copy2(f, saida / ("g5_%s%s" % (alvo, ext)))
            print("saida:", saida / ("g5_%s%s" % (alvo, ext)),
                  f.stat().st_size, "bytes")
    return hexf


def gerar_dfu_zip(hexf, destino_zip, chave, versao_app):
    nrfutil = achar_executavel("nrfutil")
    if not nrfutil:
        raise SystemExit("nrfutil nao encontrado: instale para gerar o pacote DFU")
    if not chave or not pathlib.Path(chave).exists():
        raise SystemExit("informe --key-file com a SUA chave privada .pem "
                         "(gere com: nrfutil keys generate minha_chave.pem)")
    destino_zip.parent.mkdir(parents=True, exist_ok=True)
    cmd = [str(nrfutil), "pkg", "generate", "--hw-version", "52",
           "--application-version", str(versao_app),
           "--application", str(hexf), "--sd-req", "0xB7",
           "--app-boot-validation", "VALIDATE_GENERATED_CRC",
           "--key-file", str(chave), str(destino_zip)]
    print("gerando pacote DFU:", " ".join(cmd), flush=True)
    r = subprocess.run(cmd)
    if r.returncode != 0:
        raise SystemExit("nrfutil pkg generate falhou")
    print("pacote DFU:", destino_zip, destino_zip.stat().st_size, "bytes")
    print("envie com: python tools/g5_dfu.py", destino_zip)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("alvo", nargs="?", choices=["app", "bootloader", "tudo"],
                    default="app")
    ap.add_argument("--sdk", help="pasta do nRF5 SDK 15.3.0")
    ap.add_argument("--toolchain", help="pasta da GNU Arm Embedded Toolchain")
    ap.add_argument("--saida", default="saida", help="pasta de saida (padrao: saida)")
    ap.add_argument("--check", action="store_true",
                    help="so confere SDK/toolchain/make/nrfutil, nao compila")
    ap.add_argument("--dfu-zip", help="depois de compilar o app, gerar este .zip DFU")
    ap.add_argument("--key-file", help="sua chave privada .pem para assinar o DFU")
    ap.add_argument("--app-version", type=int, default=42)
    args = ap.parse_args()

    problemas, sdk, gcc, make = conferir(args)
    if args.check:
        return 1 if problemas else 0
    if problemas:
        print("\nCorrija os problemas acima (guia: docs/FERRAMENTAS.md).")
        return 1
    preparar_sdk(sdk, gcc)
    saida = pathlib.Path(args.saida)
    alvos = ["app", "bootloader"] if args.alvo == "tudo" else [args.alvo]
    hex_app = None
    for alvo in alvos:
        hexf = compilar(alvo, sdk, make, saida)
        if alvo == "app":
            hex_app = hexf
    if args.dfu_zip:
        if not hex_app:
            raise SystemExit("--dfu-zip exige compilar o alvo app")
        gerar_dfu_zip(hex_app, pathlib.Path(args.dfu_zip),
                      args.key_file, args.app_version)
    print("BUILD_OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
