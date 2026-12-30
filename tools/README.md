# Ferramentas / Tools

Guia completo e mastigado: [docs/FERRAMENTAS.md](../docs/FERRAMENTAS.md) ·
Full spoon-fed guide: [docs/TOOLS.md](../docs/TOOLS.md)

| Ferramenta | Para quê |
|---|---|
| `g5_dfu.py` | Enviar pacote DFU assinado por Bluetooth (normal primeiro, depois DFU, com retomada) |
| `g5_build.py` | Conferir SDK/toolchain, compilar app/bootloader e gerar o pacote DFU assinado |
| `g5_swd.py` | Ler IDCODE e gravar por SWD: OpenOCD (J-Link/CMSIS-DAP/ST-Link/Pico), pyOCD, J-Link, nrfjprog ou probe ESP32/M5Stick |
| `esp32-swd-probe/` | Firmware para transformar um ESP32 comum ou M5StickC PLUS2 em gravador SWD |

```sh
pip install -r tools/requirements.txt
python tools/g5_dfu.py --scan-only
python tools/g5_dfu.py release/v0.42/g5_app_dfu_042.zip
python tools/g5_build.py --check --sdk ... --toolchain ...
python tools/g5_swd.py check --probe openocd-cmsis-dap
```
