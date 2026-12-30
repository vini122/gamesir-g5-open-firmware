// Probe SWD por bit-bang para ESP32 / M5StickC PLUS2 gravar o nRF52832
// do GameSir G5. Protocolo serial simples a 115200 (ver tools/g5_swd.py):
//
//   PING                      -> OK G5-SWD-PROBE
//   IDCODE                    -> OK 2BA01477
//   READ  <addr hex> <n>      -> OK <hex>
//   NVMC WEN | NVMC REN       -> OK   (habilita escrita / volta a leitura)
//   WRITE <addr hex> <hex> <checksum hex> -> OK
//   ERASEALL CONFIRM          -> OK   (apaga o chip inteiro!)
//   RESET                     -> OK
//
// Ligacao (3,3 V, GND comum, VDD do G5 NAO ligar, controle pelo USB):
//   M5StickC PLUS2: G25 -> CLK, G26 -> DIO, GND -> GND
//                   (o rotulo G36/G25 e o mesmo pino fisico de saida G25;
//                    G36 e so entrada no ESP32)
//   ESP32 generico: GPIO18 -> CLK, GPIO19 -> DIO, GND -> GND
// Troque os pinos abaixo se a sua placa precisar. Evite pinos de
// strapping/boot, flash e PSRAM.
//
// EXPERIMENTAL: confira sempre o IDCODE antes de qualquer apagamento.
// A mesma base de codigo serve para ESP32 generico e M5StickC PLUS2;
// o que muda e a compilacao (placa/pinos), nao o protocolo SWD.
#include <Arduino.h>

#ifndef G5_SWCLK_PIN
#if defined(G5_BOARD_M5STICKC_PLUS2)
#define G5_SWCLK_PIN 25
#define G5_SWDIO_PIN 26
#else
#define G5_SWCLK_PIN 18
#define G5_SWDIO_PIN 19
#endif
#endif

static const uint32_t DP_IDCODE = 0x0, DP_ABORT = 0x0, DP_CTRL = 0x4,
                      DP_SELECT = 0x8, DP_RDBUFF = 0xC;
static const uint32_t AP_CSW = 0x00, AP_TAR = 0x04, AP_DRW = 0x0C,
                      AP_IDR = 0xFC;
static const uint32_t NVMC_READY = 0x4001E400, NVMC_CONFIG = 0x4001E504,
                      NVMC_ERASEALL = 0x4001E50C;

static void swd_delay() { delayMicroseconds(2); }  // ~125 kHz, conservador

static void clk_pulse() {
  digitalWrite(G5_SWCLK_PIN, HIGH); swd_delay();
  digitalWrite(G5_SWCLK_PIN, LOW);  swd_delay();
}
static void write_bit(int b) {
  pinMode(G5_SWDIO_PIN, OUTPUT);
  digitalWrite(G5_SWDIO_PIN, b ? HIGH : LOW);
  clk_pulse();
}
static int read_bit() {
  pinMode(G5_SWDIO_PIN, INPUT_PULLUP);
  digitalWrite(G5_SWCLK_PIN, HIGH); swd_delay();
  int b = digitalRead(G5_SWDIO_PIN);
  digitalWrite(G5_SWCLK_PIN, LOW);  swd_delay();
  return b;
}
static void write_bits(uint32_t v, int n) {
  for (int i = 0; i < n; i++) write_bit((v >> i) & 1);
}
static uint32_t read_bits(int n) {
  uint32_t v = 0;
  for (int i = 0; i < n; i++) v |= (uint32_t)read_bit() << i;
  return v;
}
static int parity32(uint32_t v) {
  v ^= v >> 16; v ^= v >> 8; v ^= v >> 4; v &= 0xF;
  return (0x6996 >> v) & 1;
}

// Uma transacao SWD. ack: 1=OK, 2=WAIT, 4=FAULT.
static bool swd_transfer(bool ap, bool read, uint32_t addr, uint32_t *data) {
  for (int tentativa = 0; tentativa < 50; tentativa++) {
    int a2 = (addr >> 2) & 1, a3 = (addr >> 3) & 1;
    write_bit(1);                 // start
    write_bit(ap ? 1 : 0);        // APnDP
    write_bit(read ? 1 : 0);      // RnW
    write_bit(a2); write_bit(a3);
    write_bit((ap ^ read ^ a2 ^ a3) & 1);  // paridade do cabecalho
    write_bit(0);                 // stop
    write_bit(1);                 // park
    read_bit();                   // turnaround
    uint32_t ack = read_bits(3);
    if (ack == 2) {               // WAIT: tenta de novo
      for (int i = 0; i < 8; i++) clk_pulse();
      continue;
    }
    if (ack != 1) return false;
    if (read) {
      uint32_t v = read_bits(32);
      int p = read_bit();
      read_bit();                 // turnaround
      write_bits(0, 8);           // idle
      if (p != parity32(v)) return false;
      *data = v;
    } else {
      read_bit();                 // turnaround
      write_bits(*data, 32);
      write_bit(parity32(*data));
      write_bits(0, 8);           // idle
    }
    return true;
  }
  return false;
}

static bool dp_read(uint32_t addr, uint32_t *v) {
  return swd_transfer(false, true, addr, v);
}
static bool dp_write(uint32_t addr, uint32_t v) {
  return swd_transfer(false, false, addr, &v);
}
static bool ap_read(uint32_t addr, uint32_t *v) {
  // leitura de AP e postada: o valor vem na leitura seguinte (RDBUFF)
  if (!swd_transfer(true, true, addr, v)) return false;
  return dp_read(DP_RDBUFF, v);
}
static bool ap_write(uint32_t addr, uint32_t v) {
  return swd_transfer(true, false, addr, &v);
}

static bool swd_init(uint32_t *idcode) {
  pinMode(G5_SWCLK_PIN, OUTPUT);
  digitalWrite(G5_SWCLK_PIN, LOW);
  pinMode(G5_SWDIO_PIN, OUTPUT);
  digitalWrite(G5_SWDIO_PIN, HIGH);
  write_bits(0xFFFFFFFF, 32);     // line reset
  write_bits(0xFFFFFFFF, 32);
  write_bits(0xE79E, 16);         // JTAG -> SWD
  write_bits(0xFFFFFFFF, 32);
  write_bits(0, 8);
  if (!dp_read(DP_IDCODE, idcode)) return false;
  dp_write(DP_ABORT, 0x1E);       // limpa flags de erro
  dp_write(DP_SELECT, 0);
  dp_write(DP_CTRL, 0x50000000);  // liga alimentacao de debug/sistema
  for (int i = 0; i < 100; i++) {
    uint32_t ctrl = 0;
    if (dp_read(DP_CTRL, &ctrl) && (ctrl & 0xA0000000) == 0xA0000000) break;
    delay(1);
  }
  uint32_t idr = 0;
  dp_write(DP_SELECT, 0xF0);      // banco F do AP0
  ap_read(AP_IDR, &idr);
  dp_write(DP_SELECT, 0);
  // CSW: 32 bits, auto-incremento de endereco ligado
  return ap_write(AP_CSW, 0x23000012);
}

static bool mem_read(uint32_t addr, uint32_t *v) {
  return ap_write(AP_TAR, addr) && ap_read(AP_DRW, v);
}
static bool mem_write(uint32_t addr, uint32_t v) {
  return ap_write(AP_TAR, addr) && ap_write(AP_DRW, v);
}
static bool nvmc_ready() {
  for (int i = 0; i < 10000; i++) {
    uint32_t r = 0;
    if (mem_read(NVMC_READY, &r) && (r & 1)) return true;
    delay(1);
  }
  return false;
}

static void ok(const String &extra = "") {
  Serial.println(extra.length() ? "OK " + extra : "OK");
}
static void err(const char *msg) { Serial.print("ERR "); Serial.println(msg); }

static int hexval(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

void setup() {
  Serial.begin(115200);
  pinMode(G5_SWCLK_PIN, OUTPUT);
  digitalWrite(G5_SWCLK_PIN, LOW);
  pinMode(G5_SWDIO_PIN, INPUT_PULLUP);
}

void loop() {
  if (!Serial.available()) return;
  String linha = Serial.readStringUntil('\n');
  linha.trim();
  if (!linha.length()) return;

  if (linha == "PING") { ok("G5-SWD-PROBE"); return; }

  if (linha == "IDCODE") {
    uint32_t id = 0;
    if (swd_init(&id)) {
      char buf[16]; snprintf(buf, sizeof(buf), "%08lX", (unsigned long)id);
      ok(buf);
    } else err("sem resposta SWD (fios/alimentacao?)");
    return;
  }

  if (linha.startsWith("READ ")) {
    uint32_t addr = strtoul(linha.substring(5, 13).c_str(), nullptr, 16);
    int n = linha.substring(14).toInt();
    if (n <= 0 || n > 1024) { err("tamanho invalido"); return; }
    uint32_t id = 0;
    if (!swd_init(&id)) { err("swd_init"); return; }
    String hex;
    for (int i = 0; i < n; i += 4) {
      uint32_t v = 0;
      if (!mem_read(addr + i, &v)) { err("leitura"); return; }
      for (int b = 0; b < 4 && i + b < n; b++) {
        char buf[3]; snprintf(buf, sizeof(buf), "%02X", (v >> (8 * b)) & 0xFF);
        hex += buf;
      }
    }
    ok(hex);
    return;
  }

  if (linha == "NVMC WEN" || linha == "NVMC REN") {
    uint32_t id = 0;
    if (!swd_init(&id)) { err("swd_init"); return; }
    // CONFIG: 0=leitura, 1=escrita, 2=apagar
    if (!mem_write(NVMC_CONFIG, linha.endsWith("WEN") ? 1 : 0) || !nvmc_ready())
      err("NVMC CONFIG");
    else ok();
    return;
  }

  if (linha.startsWith("WRITE ")) {
    // WRITE <addr8> <hex> <checksum2>
    uint32_t addr = strtoul(linha.substring(6, 14).c_str(), nullptr, 16);
    int espaco = linha.lastIndexOf(' ');
    String hex = linha.substring(15, espaco);
    int soma_esperada = (int)strtoul(linha.substring(espaco + 1).c_str(), nullptr, 16);
    if (hex.length() % 8 != 0) { err("WRITE precisa de multiplos de 4 bytes"); return; }
    int soma = 0;
    for (unsigned i = 0; i < hex.length(); i += 2)
      soma += hexval(hex[i]) * 16 + hexval(hex[i + 1]);
    if ((soma & 0xFF) != soma_esperada) { err("checksum"); return; }
    uint32_t id = 0;
    if (!swd_init(&id)) { err("swd_init"); return; }
    // swd_init nao mexe no NVMC: a escrita continua habilitada pelo WEN
    for (unsigned i = 0; i < hex.length(); i += 8) {
      uint32_t v = 0;
      for (int b = 0; b < 4; b++) {
        int byte_v = hexval(hex[i + 2 * b]) * 16 + hexval(hex[i + 2 * b + 1]);
        v |= (uint32_t)byte_v << (8 * b);
      }
      if (!mem_write(addr + i / 2, v) || !nvmc_ready()) { err("escrita"); return; }
    }
    ok();
    return;
  }

  if (linha == "ERASEALL CONFIRM") {
    uint32_t id = 0;
    if (!swd_init(&id)) { err("swd_init"); return; }
    if (id != 0x2BA01477) { err("IDCODE inesperado, nao apago"); return; }
    mem_write(NVMC_CONFIG, 2);
    mem_write(NVMC_ERASEALL, 1);
    delay(300);  // ERASEALL leva dezenas de ms; READY confirma
    bool pronto = nvmc_ready();
    mem_write(NVMC_CONFIG, 0);
    if (pronto) ok(); else err("ERASEALL nao terminou");
    return;
  }

  if (linha == "RESET") {
    uint32_t id = 0;
    if (!swd_init(&id)) { err("swd_init"); return; }
    mem_write(0xE000ED0C, 0x05FA0004);  // AIRCR SYSRESETREQ
    ok();
    return;
  }

  err("comando desconhecido");
}
