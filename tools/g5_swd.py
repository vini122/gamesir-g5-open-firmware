#!/usr/bin/env python3
"""Grava o GameSir G5 pela interface SWD (primeira instalacao/recuperacao).

Suporta varias sondas, no Windows, Linux e macOS:

    --probe openocd-jlink      J-Link via OpenOCD
    --probe openocd-cmsis-dap  CMSIS-DAP/DAPLink/Pico Debugprobe via OpenOCD
    --probe openocd-stlink     ST-Link via OpenOCD
    --probe pyocd              qualquer sonda CMSIS-DAP via pyOCD
    --probe jlink              J-Link Commander direto
    --probe nrfjprog           Nordic Command Line Tools
    --probe esp32-serial       ESP32/M5StickC com o firmware de
                               tools/esp32-swd-probe (porta serial)

Exemplos:
    python tools/g5_swd.py check --probe openocd-cmsis-dap
    python tools/g5_swd.py flash --probe pyocd \
        --softdevice s132.hex --bootloader g5_bootloader.hex \
        --app g5_app.hex --settings settings.hex
    python tools/g5_swd.py flash --probe esp32-serial --port COM5 \
        --imagem-completa release/v0.42/g5_completo_042.bin
    python tools/g5_swd.py flash --probe openocd-jlink --app g5_app.hex \
        --sem-apagar --dry-run

ATENCAO: apagar o chip (ERASEALL) apaga o firmware original para sempre
(APPROTECT impede backup). Por isso o apagamento so acontece com a
confirmacao explicita --apagar-original, e o comando `check` (leitura do
IDCODE) deve passar antes. Ligue so CLK, DIO e GND; VDD e so sense.
"""
import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import time

IDCODE_ESPERADO = 0x2BA01477
REGIOES = {  # nome -> endereco de gravacao
    "softdevice": 0x00000,
    "app": 0x26000,
    "bootloader": 0x78000,
    "settings": 0x7F000,
}
OPENOCD_INTERFACES = {
    "openocd-jlink": "interface/jlink.cfg",
    "openocd-cmsis-dap": "interface/cmsis-dap.cfg",
    "openocd-stlink": "interface/stlink.cfg",
}


def rodar(cmd, dry=False):
    print("+", " ".join(str(c) for c in cmd), flush=True)
    if dry:
        return 0
    return subprocess.run([str(c) for c in cmd]).returncode


def exigir(nome, dica):
    exe = shutil.which(nome)
    if not exe:
        raise SystemExit("%s nao encontrado no PATH. %s" % (nome, dica))
    return exe


# ---------- Intel HEX / binario ----------
def ler_intel_hex(caminho):
    """Devolve lista de (endereco, bytes) contiguos."""
    segmentos, base, atual_addr, atual = [], 0, None, bytearray()
    for linha in pathlib.Path(caminho).read_text().splitlines():
        linha = linha.strip()
        if not linha.startswith(":"):
            continue
        dados = bytes.fromhex(linha[1:])
        conta, addr, tipo = dados[0], (dados[1] << 8) | dados[2], dados[3]
        corpo = dados[4:4 + conta]
        if tipo == 0x00:
            endereco = base + addr
            if atual_addr is None or endereco != atual_addr + len(atual):
                if atual:
                    segmentos.append((atual_addr, bytes(atual)))
                atual_addr, atual = endereco, bytearray()
            atual += corpo
        elif tipo == 0x04:
            base = ((corpo[0] << 8) | corpo[1]) << 16
        elif tipo == 0x02:
            base = ((corpo[0] << 8) | corpo[1]) << 4
        elif tipo == 0x01:
            break
    if atual:
        segmentos.append((atual_addr, bytes(atual)))
    return segmentos


def segmentos_do_arquivo(caminho, endereco_bin=None):
    p = pathlib.Path(caminho)
    if p.suffix.lower() == ".hex":
        return ler_intel_hex(p)
    if endereco_bin is None:
        raise SystemExit("%s e .bin: preciso saber o endereco" % caminho)
    return [(endereco_bin, p.read_bytes())]


# ---------- OpenOCD ----------
def openocd_cmd(args, comandos):
    exe = exigir("openocd", "Instale o OpenOCD ou use outra --probe.")
    cmd = [exe, "-f", OPENOCD_INTERFACES[args.probe],
           "-c", "transport select swd",
           "-f", "target/nrf52.cfg",
           "-c", "adapter speed %d" % args.velocidade]
    for c in comandos:
        cmd += ["-c", c]
    cmd += ["-c", "shutdown"]
    return cmd


def openocd_check(args):
    return rodar(openocd_cmd(args, ["init", "halt", "mdw 0x10000000 1",
                                    "resume"]), args.dry_run)


def openocd_flash(args, arquivos):
    comandos = ["init", "halt"]
    if not args.sem_apagar:
        comandos.append("nrf52 mass_erase")
    for caminho in arquivos:
        comandos.append("program %s verify" %
                        str(pathlib.Path(caminho).resolve()).replace("\\", "/"))
    comandos += ["reset run"]
    return rodar(openocd_cmd(args, comandos), args.dry_run)


# ---------- pyOCD ----------
def pyocd_flash(args, arquivos, check=False):
    exe = exigir("pyocd", "Instale com: pip install pyocd")
    if check:
        return rodar([exe, "list"], args.dry_run)
    if not args.sem_apagar:
        rc = rodar([exe, "erase", "--chip", "-t", "nrf52832",
                    "-f", str(args.velocidade * 1000)], args.dry_run)
        if rc:
            return rc
    for caminho, endereco in arquivos:
        cmd = [exe, "flash", "-t", "nrf52832",
               "-f", str(args.velocidade * 1000)]
        if pathlib.Path(caminho).suffix.lower() == ".bin":
            cmd += ["--base-address", hex(endereco)]
        cmd.append(caminho)
        rc = rodar(cmd, args.dry_run)
        if rc:
            return rc
    return 0


# ---------- J-Link Commander ----------
def jlink_flash(args, arquivos, check=False):
    exe = (shutil.which("JLinkExe") or shutil.which("JLink")
           or shutil.which("jlink"))
    if not exe:
        raise SystemExit("J-Link Commander nao encontrado no PATH.")
    linhas = ["si SWD", "speed %d" % args.velocidade, "device nRF52832_xxAA",
              "connect", "halt"]
    if check:
        linhas += ["mem32 0x10000000 1"]
    else:
        if not args.sem_apagar:
            linhas.append("erase")
        for caminho, endereco in arquivos:
            if pathlib.Path(caminho).suffix.lower() == ".bin":
                linhas.append("loadbin %s %s" % (caminho, hex(endereco)))
            else:
                linhas.append("loadfile %s" % caminho)
        linhas.append("r")
        linhas.append("g")
    linhas.append("exit")
    script = pathlib.Path("g5_jlink.jlink")
    print("script J-Link:\n" + "\n".join(linhas))
    if args.dry_run:
        return 0
    script.write_text("\n".join(linhas) + "\n")
    try:
        return subprocess.run([exe, "-CommanderScript", str(script)]).returncode
    finally:
        script.unlink(missing_ok=True)


# ---------- nrfjprog ----------
def nrfjprog_flash(args, arquivos, check=False):
    exe = exigir("nrfjprog", "Instale o Nordic Command Line Tools.")
    if check:
        return rodar([exe, "--ids"], args.dry_run)
    if not args.sem_apagar:
        rc = rodar([exe, "-f", "NRF52", "--eraseall"], args.dry_run)
        if rc:
            return rc
    for caminho, _ in arquivos:
        rc = rodar([exe, "-f", "NRF52", "--program", caminho, "--verify"],
                   args.dry_run)
        if rc:
            return rc
    return rodar([exe, "-f", "NRF52", "--reset"], args.dry_run)


# ---------- ESP32/M5Stick serial ----------
class Esp32Serial:
    """Fala com tools/esp32-swd-probe: linhas de texto a 115200."""

    def __init__(self, porta, dry=False):
        self.dry = dry
        self.ser = None
        if dry:
            print("(dry-run) porta serial", porta)
            return
        try:
            import serial
        except ImportError:
            raise SystemExit("Falta pyserial: pip install pyserial")
        self.ser = serial.Serial(porta, 115200, timeout=10)
        time.sleep(2)  # ESP32 reinicia ao abrir a porta
        self.ser.reset_input_buffer()
        print("probe respondeu:", self.comando("PING"))

    def comando(self, linha, timeout=30):
        print(">", linha[:80] + ("..." if len(linha) > 80 else ""), flush=True)
        if self.dry:
            return "OK (dry-run)"
        self.ser.write((linha + "\n").encode())
        fim = time.time() + timeout
        while time.time() < fim:
            resp = self.ser.readline().decode(errors="ignore").strip()
            if resp:
                print("<", resp, flush=True)
                if resp.startswith("ERR"):
                    raise RuntimeError("probe recusou: " + resp)
                if resp.startswith("OK"):
                    return resp
        raise RuntimeError("sem resposta da probe para: " + linha[:40])

    def check(self):
        resp = self.comando("IDCODE")
        if self.dry:
            return 0
        valor = int(resp.split()[-1], 16)
        print("IDCODE lido: 0x%08X (esperado 0x%08X)" % (valor, IDCODE_ESPERADO))
        return 0 if valor == IDCODE_ESPERADO else 1

    def apagar(self):
        self.comando("ERASEALL CONFIRM", timeout=60)

    def gravar_segmento(self, endereco, dados):
        # palavras de 4 bytes, alinhado, preenchendo com 0xFF
        if endereco % 4:
            raise SystemExit("endereco nao alinhado a 4 bytes: %#x" % endereco)
        dados = dados + b"\xff" * (-len(dados) % 4)
        self.comando("NVMC WEN")
        try:
            for i in range(0, len(dados), 256):
                pedaco = dados[i:i + 256]
                if all(b == 0xFF for b in pedaco):
                    continue  # flash apagada ja e 0xFF
                soma = sum(pedaco) & 0xFF
                self.comando("WRITE %08X %s %02X" %
                             (endereco + i, pedaco.hex().upper(), soma))
        finally:
            self.comando("NVMC REN")

    def verificar_segmento(self, endereco, dados):
        for i in range(0, len(dados), 256):
            pedaco = dados[i:i + 256]
            resp = self.comando("READ %08X %d" % (endereco + i, len(pedaco)))
            if self.dry:
                continue
            lido = bytes.fromhex(resp.split()[-1])
            if lido != pedaco:
                raise RuntimeError("verificacao falhou em %#x" % (endereco + i))
        print("verificado %#x (%d bytes)" % (endereco, len(dados)))


def esp32_flash(args, arquivos, check=False):
    if not args.port and not args.dry_run:
        raise SystemExit("informe --port (ex.: COM5 no Windows, "
                         "/dev/ttyUSB0 no Linux, /dev/cu.usbserial-* no macOS)")
    probe = Esp32Serial(args.port or "COM?", args.dry_run)
    rc = probe.check()
    if rc or check:
        return rc
    if not args.sem_apagar:
        probe.apagar()
        rc = probe.check()  # depois do ERASEALL a leitura libera
        if rc:
            return rc
    for caminho, endereco in arquivos:
        for addr, dados in segmentos_do_arquivo(caminho, endereco):
            if addr >= 0x10000000:
                print("gravando UICR %#x (%d bytes)" % (addr, len(dados)))
            else:
                print("gravando %#x (%d bytes) de %s" % (addr, len(dados), caminho))
            probe.gravar_segmento(addr, dados)
            probe.verificar_segmento(addr, dados)
    probe.comando("RESET")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("acao", choices=["check", "flash"])
    ap.add_argument("--probe", required=True,
                    choices=list(OPENOCD_INTERFACES) +
                    ["pyocd", "jlink", "nrfjprog", "esp32-serial"])
    ap.add_argument("--port", help="porta serial da probe ESP32/M5Stick")
    ap.add_argument("--velocidade", type=int, default=500,
                    help="clock SWD em kHz (padrao 500; baixe se oscilar)")
    ap.add_argument("--softdevice")
    ap.add_argument("--bootloader")
    ap.add_argument("--app")
    ap.add_argument("--settings")
    ap.add_argument("--imagem-completa",
                    help=".bin de 512 KiB gravado a partir de 0x00000")
    ap.add_argument("--sem-apagar", action="store_true",
                    help="nao fazer ERASEALL (atualizar so uma regiao)")
    ap.add_argument("--apagar-original", action="store_true",
                    help="confirmo apagar o chip (apaga o firmware original)")
    ap.add_argument("--dry-run", action="store_true",
                    help="so mostra os comandos, nao grava nada")
    args = ap.parse_args()

    arquivos = []
    if args.imagem_completa:
        arquivos.append((args.imagem_completa, 0x00000))
    for nome in ("softdevice", "bootloader", "app", "settings"):
        caminho = getattr(args, nome)
        if caminho:
            arquivos.append((caminho, REGIOES[nome]))
    for caminho, _ in arquivos:
        if not pathlib.Path(caminho).exists():
            raise SystemExit("arquivo nao encontrado: " + caminho)

    if args.acao == "flash":
        if not arquivos:
            ap.error("informe ao menos um arquivo para gravar")
        if not args.sem_apagar and not args.apagar_original and not args.dry_run:
            print("PARANDO: gravar com apagamento apaga o firmware original "
                  "para sempre (APPROTECT, sem backup).\n"
                  "Rode antes:  python tools/g5_swd.py check --probe %s\n"
                  "E, se for isso mesmo, repita com --apagar-original.\n"
                  "Para atualizar so uma regiao sem apagar: --sem-apagar."
                  % args.probe, file=sys.stderr)
            return 2

    check = args.acao == "check"
    if args.probe in OPENOCD_INTERFACES:
        rc = openocd_check(args) if check else \
            openocd_flash(args, [c for c, _ in arquivos])
    elif args.probe == "pyocd":
        rc = pyocd_flash(args, arquivos, check)
    elif args.probe == "jlink":
        rc = jlink_flash(args, arquivos, check)
    elif args.probe == "nrfjprog":
        rc = nrfjprog_flash(args, arquivos, check)
    else:
        rc = esp32_flash(args, arquivos, check)
    print("SWD_OK" if rc == 0 else "SWD falhou com codigo %d" % rc)
    return rc


if __name__ == "__main__":
    sys.exit(main())
