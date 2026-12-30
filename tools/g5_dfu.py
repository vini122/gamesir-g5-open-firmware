#!/usr/bin/env python3
"""Envia um pacote DFU assinado (.zip) para o GameSir G5 por Bluetooth.

Funciona em Windows, Linux e macOS (usa a biblioteca `bleak`).
Procura primeiro o controle em modo normal (qualquer um dos tres modos:
Gamesir-G5, Wireless Controller, Xbox Wireless Controller), pede para ele
reiniciar em DFU pelo servico buttonless e entao envia o pacote para o
anuncio Gamesir-G5-DFU. Se a conexao cair no meio, reconecta e retoma
pelo offset/CRC que o bootloader ja gravou.

Uso:
    pip install bleak
    python g5_dfu.py release/v0.42/g5_app_dfu_042.zip
    python g5_dfu.py pacote.zip --scan-only     # so procura, nao envia
    python g5_dfu.py pacote.zip --tentativas 5 --prn 8
"""
import argparse
import asyncio
import binascii
import json
import struct
import sys
import zipfile

CTRL = "8ec90001-f315-4f60-9fb8-838830daea50"   # DFU control point
PKT = "8ec90002-f315-4f60-9fb8-838830daea50"    # DFU packet
BTN = "8ec90003-f315-4f60-9fb8-838830daea50"    # buttonless DFU
NOMES_NORMAIS = ["Gamesir-G5", "Wireless Controller", "Xbox Wireless Controller"]
NOME_DFU = "Gamesir-G5-DFU"


def crc32(dados, crc=0):
    return binascii.crc32(dados, crc) & 0xFFFFFFFF


def ler_pacote(caminho):
    """Le manifest.json + .dat (init packet) + .bin (firmware) do .zip DFU."""
    with zipfile.ZipFile(caminho) as z:
        nomes = z.namelist()
        if "manifest.json" not in nomes:
            raise SystemExit("pacote sem manifest.json: nao e um pacote DFU Nordic")
        manifesto = json.loads(z.read("manifest.json"))
        app = manifesto.get("manifest", {}).get("application", {})
        dat_nome = app.get("dat_file")
        bin_nome = app.get("bin_file")
        if not dat_nome or not bin_nome:
            # reserva: primeiro .dat e primeiro .bin do zip
            dat_nome = next((n for n in nomes if n.endswith(".dat")), None)
            bin_nome = next((n for n in nomes if n.endswith(".bin")), None)
        if not dat_nome or not bin_nome:
            raise SystemExit("pacote sem .dat/.bin de aplicativo")
        return z.read(dat_nome), z.read(bin_nome)


class DFU:
    """Protocolo Secure DFU da Nordic (objetos command/data)."""

    def __init__(self, client, prn=8):
        self.c = client
        self.prn = prn
        self.fila = asyncio.Queue()
        mtu = getattr(client, "mtu_size", 23) or 23
        self.payload = max(20, min(mtu - 3, 244))
        print("MTU", mtu, "->", self.payload, "bytes por pacote", flush=True)

    def _notif(self, sender, data):
        self.fila.put_nowait(bytes(data))

    async def iniciar(self):
        await self.c.start_notify(CTRL, self._notif)

    async def comando(self, dados, espera=0x60, timeout=15):
        while not self.fila.empty():
            self.fila.get_nowait()
        await self.c.write_gatt_char(CTRL, bytes(dados), response=True)
        fim = asyncio.get_event_loop().time() + timeout
        while True:
            resto = fim - asyncio.get_event_loop().time()
            if resto <= 0:
                raise RuntimeError("sem resposta do bootloader " + bytes(dados).hex())
            resp = await asyncio.wait_for(self.fila.get(), resto)
            if resp and resp[0] == espera and len(resp) >= 3 and resp[1] == dados[0]:
                if resp[2] != 1:
                    raise RuntimeError(
                        "bootloader recusou %02x codigo %02x" % (dados[0], resp[2]))
                return resp

    async def select(self, tipo):
        r = await self.comando([6, tipo])
        return struct.unpack("<III", r[3:15])  # maximo, offset, crc

    async def enviar_objeto(self, tipo, dados, rotulo, progresso=None, forcar=False):
        maximo, offset, crc = await self.select(tipo)
        print(rotulo + ": maximo", maximo, "ja gravado", offset, flush=True)
        if not forcar and offset == len(dados) and crc == crc32(dados):
            await self.comando([4])  # execute
            return
        pos = 0
        retomar_inicial = 0
        if not forcar and 0 < offset <= len(dados) and crc == crc32(dados[:offset]):
            pos = offset - (offset % maximo)
            retomar_inicial = offset - pos
            print(rotulo + ": retomando de", offset, flush=True)
        while pos < len(dados):
            pedaco = dados[pos:pos + maximo]
            retomar = retomar_inicial
            retomar_inicial = 0
            if not retomar:
                await self.comando([1, tipo] + list(struct.pack("<I", len(pedaco))))
            enviado = retomar
            pacotes = 0
            while enviado < len(pedaco):
                trecho = pedaco[enviado:enviado + self.payload]
                # response=True e obrigatorio: sem confirmacao perde pacote
                await self.c.write_gatt_char(PKT, trecho, response=True)
                enviado += len(trecho)
                pacotes += 1
                if progresso:
                    progresso(pos + enviado)
                if self.prn and pacotes % self.prn == 0:
                    try:
                        await asyncio.wait_for(self.fila.get(), 2)
                    except asyncio.TimeoutError:
                        pass
            r = await self.comando([3])  # calc checksum
            off2, crc2 = struct.unpack("<II", r[3:11])
            if off2 != pos + len(pedaco) or crc2 != crc32(dados[:pos + len(pedaco)]):
                raise RuntimeError(rotulo + ": CRC nao confere")
            print(rotulo + ": bloco conferido, executando", flush=True)
            await self.comando([4], timeout=30)  # execute
            pos += len(pedaco)


async def achar(nome, timeout=20):
    from bleak import BleakScanner
    print("procurando", nome, "...", flush=True)
    try:
        dev = await BleakScanner.find_device_by_name(nome, timeout=timeout)
    except Exception as e:
        print("scan", nome, "falhou:", e, flush=True)
        return None
    print("achado:", dev, flush=True)
    return dev


async def achar_normal(timeout=24):
    for nome in NOMES_NORMAIS:
        dev = await achar(nome, max(6, timeout // 3))
        if dev:
            return dev
    return None


async def esperar_dfu(rodadas=3):
    for _ in range(rodadas):
        dev = await achar(NOME_DFU, 20)
        if dev:
            return dev
    return None


async def entrar_dfu(rodadas=5):
    """Normal primeiro, depois DFU. Cair ao escrever buttonless nao aborta:
    o controle pode ja ter reiniciado em DFU."""
    from bleak import BleakClient
    ultimo = None
    for rodada in range(1, rodadas + 1):
        print("rodada DFU", rodada, "de", rodadas,
              ": normal primeiro, depois DFU", flush=True)
        dev = await achar_normal(24)
        if not dev:
            dev = await achar(NOME_DFU, 15)
            if dev:
                return dev
            print("nenhum anuncio nesta rodada; aguardando e repetindo", flush=True)
            await asyncio.sleep(3)
            continue
        try:
            async with BleakClient(dev, timeout=20) as c:
                if not c.is_connected:
                    raise RuntimeError("Not connected ao abrir cliente")
                chars = [ch.uuid.lower() for s in c.services
                         for ch in s.characteristics]
                if BTN not in chars:
                    raise RuntimeError("buttonless DFU nao encontrado neste aparelho")
                try:
                    await c.start_notify(
                        BTN, lambda s, d: print("resposta buttonless:",
                                                bytes(d).hex(), flush=True))
                except Exception as e:
                    print("sem notificacao buttonless (ok):", e, flush=True)
                await asyncio.sleep(1)
                if not c.is_connected:
                    raise RuntimeError("Not connected antes do buttonless")
                await c.write_gatt_char(BTN, b"\x01", response=True)
                print("pedido DFU enviado, reiniciando...", flush=True)
            await asyncio.sleep(3)
        except Exception as e:
            ultimo = e
            print("buttonless rodada", rodada, "caiu:", e,
                  "; conferindo se ja entrou em DFU", flush=True)
            await asyncio.sleep(3)
        dev = await esperar_dfu()
        if dev:
            return dev
        print("ainda sem", NOME_DFU, "; repetindo normal primeiro", flush=True)
        await asyncio.sleep(3)
    raise RuntimeError("nao entrou em DFU apos %d rodadas: %s" % (rodadas, ultimo))


async def enviar(dat, firmware, tentativas=5, prn=8):
    from bleak import BleakClient
    dev = await entrar_dfu()
    ultimo = None
    for tentativa in range(1, tentativas + 1):
        try:
            async with BleakClient(dev, timeout=20) as c:
                if not c.is_connected:
                    raise RuntimeError("Not connected no DFU")
                dfu = DFU(c, prn=prn)
                await dfu.iniciar()
                await dfu.comando([2, prn & 255, (prn >> 8) & 255])  # set PRN
                # init packet sempre forcado: reenviar reinicia a transferencia
                await dfu.enviar_objeto(1, dat, "init packet", forcar=True)
                ultimo_pct = [-1]

                def progresso(n):
                    pct = n * 100 // len(firmware)
                    if pct != ultimo_pct[0]:
                        ultimo_pct[0] = pct
                        print("%d%% %d/%d bytes" % (pct, n, len(firmware)),
                              flush=True)

                await dfu.enviar_objeto(2, firmware, "firmware", progresso)
            print("100% firmware enviado e executado", flush=True)
            break
        except Exception as e:
            ultimo = e
            print("tentativa", tentativa, "falhou:", e, flush=True)
            if tentativa < tentativas:
                await asyncio.sleep(3)
                novo = await achar_normal(18)
                if novo:
                    print("voltou em modo normal; reentrando em DFU", flush=True)
                    dev = await entrar_dfu()
                else:
                    novo = await achar(NOME_DFU, 20)
                    dev = novo if novo else await entrar_dfu()
    else:
        raise RuntimeError("DFU falhou apos %d tentativas: %s"
                           % (tentativas, ultimo))
    dev = await achar_normal(30)
    print("anuncio apos instalar:", getattr(dev, "name", None),
          getattr(dev, "address", None), flush=True)
    print("controle voltou anunciando (nome do modo atual)" if dev
          else "nao vi anuncio ainda; confira no Bluetooth", flush=True)


async def scan_only():
    dev = await achar_normal(24)
    if not dev:
        dev = await achar(NOME_DFU, 15)
    print("resultado:", dev)
    return 0 if dev else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pacote", nargs="?", help="pacote DFU assinado .zip")
    ap.add_argument("--scan-only", action="store_true",
                    help="so procura o controle, nao envia nada")
    ap.add_argument("--tentativas", type=int, default=5)
    ap.add_argument("--prn", type=int, default=8,
                    help="packet receipt notification (padrao 8)")
    args = ap.parse_args()
    try:
        import bleak  # noqa: F401
    except ImportError:
        print("Falta a biblioteca bleak. Instale com:\n"
              "    pip install bleak", file=sys.stderr)
        return 2
    if args.scan_only:
        return asyncio.run(scan_only())
    if not args.pacote:
        ap.error("informe o pacote .zip (ou use --scan-only)")
    dat, firmware = ler_pacote(args.pacote)
    print("init packet:", len(dat), "firmware:", len(firmware), flush=True)
    asyncio.run(enviar(dat, firmware, args.tentativas, args.prn))
    print("DFU_OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
