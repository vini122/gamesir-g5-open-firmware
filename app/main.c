/**
 * Copyright (c) 2014 - 2019, Nordic Semiconductor ASA
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form, except as embedded into a Nordic
 *    Semiconductor ASA integrated circuit in a product or a software update for
 *    such product, must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other
 *    materials provided with the distribution.
 *
 * 3. Neither the name of Nordic Semiconductor ASA nor the names of its
 *    contributors may be used to endorse or promote products derived from this
 *    software without specific prior written permission.
 *
 * 4. This software, with or without modification, must only be used with a
 *    Nordic Semiconductor ASA integrated circuit.
 *
 * 5. Any software provided in binary form under this license must not be reverse
 *    engineered, decompiled, modified and/or disassembled.
 *
 * THIS SOFTWARE IS PROVIDED BY NORDIC SEMICONDUCTOR ASA "AS IS" AND ANY EXPRESS
 * OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY, NONINFRINGEMENT, AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL NORDIC SEMICONDUCTOR ASA OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE
 * GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
 * OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */
/** @example examples/ble_peripheral/ble_app_buttonless_dfu
 *
 * @brief Secure DFU Buttonless Service Application main file.
 *
 * This file contains the source code for a sample application using the proprietary
 * Secure DFU Buttonless Service. This is a template application that can be modified
 * to your needs. To extend the functionality of this application, please find
 * locations where the comment "// YOUR_JOB:" is present and read the comments.
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "nrf_dfu_ble_svci_bond_sharing.h"
#include "nrf_svci_async_function.h"
#include "nrf_svci_async_handler.h"

#include "nordic_common.h"
#include "nrf.h"
#include "app_error.h"
#include "ble.h"
#include "ble_hci.h"
#include "ble_srv_common.h"
#include "ble_advdata.h"
#include "ble_advertising.h"
#include "ble_conn_params.h"
#include "nrf_sdh.h"
#include "nrf_sdh_soc.h"
#include "nrf_sdh_ble.h"
#include "app_timer.h"
#include "peer_manager.h"
#include "peer_manager_handler.h"
#include "bsp_btn_ble.h"
#include "ble_hci.h"
#include "ble_advdata.h"
#include "ble_advertising.h"
#include "ble_conn_state.h"
#include "ble_dfu.h"
#include "ble_hids.h"
#include "ble_bas.h"
#include "ble_dis.h"
#include "g5_core.h"
#include "g5_hw.h"
#include "g5_config.h"
#include "nrf_ble_gatt.h"
#include "nrf_ble_qwr.h"
#include "fds.h"
#include "nrf_fstorage.h"
#include "nrf_fstorage_sd.h"
#include "nrf_pwr_mgmt.h"
#include "nrf_drv_clock.h"
#include "nrf_power.h"
#include "nrf_log.h"
#include "nrf_log_ctrl.h"
#include "nrf_log_default_backends.h"
#include "nrf_bootloader_info.h"
#include "nrf_nvic.h" /* 0.41: sd_nvic_SystemReset na troca de modo */

#define DEVICE_NAME                     "Gamesir-G5"                         /**< Name of device. Will be included in the advertising data. */
#define MANUFACTURER_NAME               "GameSir"                       /**< Manufacturer. Will be passed to Device Information Service. */
#define APP_ADV_INTERVAL                300                                         /**< The advertising interval (in units of 0.625 ms. This value corresponds to 187.5 ms). */
#define APP_ADV_DURATION                18000                                       /**< The advertising duration (180 seconds) in units of 10 milliseconds. */

#define APP_BLE_OBSERVER_PRIO           3                                           /**< Application's BLE observer priority. You shouldn't need to modify this value. */
#define APP_BLE_CONN_CFG_TAG            1                                           /**< A tag identifying the SoftDevice BLE configuration. */

#define MIN_CONN_INTERVAL               MSEC_TO_UNITS(7.5, UNIT_1_25_MS)            /**< Minimum acceptable connection interval (0.1 seconds). */
#define MAX_CONN_INTERVAL               MSEC_TO_UNITS(30, UNIT_1_25_MS)            /**< Maximum acceptable connection interval (0.2 second). */
#define SLAVE_LATENCY                   0                                           /**< Slave latency. */
#define CONN_SUP_TIMEOUT                MSEC_TO_UNITS(4000, UNIT_10_MS)             /**< Connection supervisory timeout (4 seconds). */

#define FIRST_CONN_PARAMS_UPDATE_DELAY  APP_TIMER_TICKS(5000)                       /**< Time from initiating event (connect or start of notification) to first time sd_ble_gap_conn_param_update is called (5 seconds). */
#define NEXT_CONN_PARAMS_UPDATE_DELAY   APP_TIMER_TICKS(30000)                      /**< Time between each call to sd_ble_gap_conn_param_update after the first call (30 seconds). */
#define MAX_CONN_PARAMS_UPDATE_COUNT    3                                           /**< Number of attempts before giving up the connection parameter negotiation. */

#define SEC_PARAM_BOND                  1                                           /**< Perform bonding. */
#define SEC_PARAM_MITM                  0                                           /**< Man In The Middle protection not required. */
#define SEC_PARAM_LESC                  0                                           /**< LE Secure Connections not enabled. */
#define SEC_PARAM_KEYPRESS              0                                           /**< Keypress notifications not enabled. */
#define SEC_PARAM_IO_CAPABILITIES       BLE_GAP_IO_CAPS_NONE                        /**< No I/O capabilities. */
#define SEC_PARAM_OOB                   0                                           /**< Out Of Band data not available. */
#define SEC_PARAM_MIN_KEY_SIZE          7                                           /**< Minimum encryption key size. */
#define SEC_PARAM_MAX_KEY_SIZE          16                                          /**< Maximum encryption key size. */

#define DEAD_BEEF                       0xDEADBEEF                                  /**< Value used as error code on stack dump, can be used to identify stack location on stack unwind. */


NRF_BLE_GATT_DEF(m_gatt);                                                           /**< GATT module instance. */
NRF_BLE_QWR_DEF(m_qwr);                                                             /**< Context for the Queued Write module.*/
BLE_ADVERTISING_DEF(m_advertising);                                                 /**< Advertising module instance. */

static uint16_t m_conn_handle = BLE_CONN_HANDLE_INVALID;
static volatile bool m_ble_connected; /* 0.40: estado explicito p/ LED piscar ao desconectar */
/* 0.41: modos por Home+numero segurado 5 s (ligando ou ja ligado):
   Home+1 = padrao Gamesir-G5, Home+2 = PS4 (Wireless Controller,
   054C:09CC), Home+3 = Xbox (Xbox Wireless Controller, 045E:0B13),
   Home+4 = reservado (nao faz nada). Ao completar 5 s grava o modo
   em flash propria (pagina 0x6F000, fora do log 0x70000 e do FDS
   0x75000; DFU do app nao apaga) e reinicia ja no modo novo: nome,
   VID/PID, report map e formato do relatorio mudam juntos, e o
   endereco BLE muda por modo p/ o host nao reutilizar cache GATT
   do modo anterior. DFU buttonless e servico de log ficam em
   todos os modos (atualizar/recuperar sem abrir o controle). */
#define G5_MODE_DEFAULT 1u
#define G5_MODE_PS4     2u
#define G5_MODE_XBOX    3u
#define G5_MODE_FLASH_BASE 0x6F000u
#define G5_MODE_MAGIC   0x47354D44u /* "G5MD" */
static uint8_t m_mode = G5_MODE_DEFAULT;
static uint8_t m_mode_pending;    /* 0 = nenhum; senao modo gravando */
static uint8_t m_mode_write_stage; /* 1 apaga, 4 aguarda, 3 grava, 2 aguarda */
static bool m_mode_fs_ready;
static bool m_mode_combo_active;
static uint32_t m_mode_record[4];
static void g5_mode_load(void) {
    const uint32_t *w = (const uint32_t *)G5_MODE_FLASH_BASE;
    if (w[0] == G5_MODE_MAGIC && w[1] >= 1u && w[1] <= 3u &&
        w[2] == ~w[1] && w[3] == (w[0] ^ w[1] ^ 0xA5A5A5A5u))
        m_mode = (uint8_t)w[1];
}

/* 0.42: identidade e bond separados por modo.
   A 0.41 chamava sd_ble_gap_addr_set() direto e ignorava o retorno,
   antes do Peer Manager; o caminho certo e pm_id_addr_set() depois
   do pm_init(), conferindo o endereco aplicado. Alem disso, o bond
   do mesmo PC era um registro so: parear no PS4 sobrescrevia o LTK
   do padrao (e vice-versa), obrigando excluir no Windows. Agora:
   - endereco de identidade estatico distinto por modo (mesma
     derivacao da 0.41, p/ nao trocar o que ja pareou) + IRK distinto
     por modo, privacidade desligada (anuncia o endereco do modo);
   - cada bond ganha etiqueta (app data) com o modo em que nasceu e
     a identidade real do host. No boot, bonds de outros modos sao
     escondidos (identidade sintetica + IRK zerado, LTK/GATT intactos)
     e os do modo atual sao restaurados. Assim o mesmo PC pareia uma
     vez em cada modo e depois reconecta sem excluir nada. */
#define G5_BOND_TAG_MAGIC 0x4735424Du /* "G5BM" */
typedef struct {
    uint32_t magic;
    uint8_t  mode;
    uint8_t  hidden;
    uint8_t  addr_type;
    uint8_t  reserved;
    uint8_t  real_addr[6];
    uint8_t  real_irk[16];
} g5_bond_tag_t;
typedef char g5_bond_tag_size_check[(sizeof(g5_bond_tag_t) == 32u) ? 1 : -1];
static ble_gap_addr_t m_factory_addr;
static bool m_factory_addr_valid;
static ble_gap_irk_t m_mode_irk;
static g5_bond_tag_t m_bond_tag;
static pm_peer_data_bonding_t m_bond_data;
static pm_peer_id_t m_bond_peer = PM_PEER_ID_INVALID;
static uint8_t m_bond_stage;      /* 0 parado, 1 processar, 2 aguardar store, 3 etiquetar bond novo */
static uint8_t m_bond_after;      /* o que fazer quando o store confirmar */
static pm_store_token_t m_bond_token;
static bool m_bond_started, m_bond_done, m_adv_ready, m_adv_started;
static uint16_t m_bond_wait_ticks, m_bond_tag_retries;
static void advertising_start(bool erase_bonds);
#define G5_BOND_AFTER_ADVANCE     1u
#define G5_BOND_AFTER_HIDE_BOND   2u
#define G5_BOND_AFTER_UNHIDE_TAG  3u
#define G5_BOND_AFTER_TAG_DONE    4u
static void g5_bond_maybe_start_adv(void) {
    if (m_adv_ready && m_bond_done && !m_adv_started) {
        m_adv_started = true;
        advertising_start(false);
    }
}
static void g5_bond_finish(void) {
    m_bond_stage = 0;
    m_bond_done = true;
    g5_bond_maybe_start_adv();
}
static void g5_bond_synthetic_addr(uint8_t mode, const uint8_t real[6], uint8_t out[6]) {
    static const uint8_t mask0[4] = {0u, 0x5Au, 0xA5u, 0xF0u};
    static const uint8_t mask1[4] = {0u, 0xC3u, 0x3Cu, 0x96u};
    memcpy(out, real, 6u);
    out[0] ^= mask0[mode & 3u];
    out[1] ^= mask1[mode & 3u];
}
static ret_code_t g5_bond_store_tag(uint8_t after) {
    ret_code_t err = pm_peer_data_app_data_store(m_bond_peer, &m_bond_tag,
                                                 (uint16_t)sizeof(m_bond_tag), &m_bond_token);
    if (err == NRF_SUCCESS) { m_bond_stage = 2u; m_bond_after = after; }
    return err;
}
static ret_code_t g5_bond_store_bonding(uint8_t after) {
    ret_code_t err = pm_peer_data_bonding_store(m_bond_peer, &m_bond_data, &m_bond_token);
    if (err == NRF_SUCCESS) { m_bond_stage = 2u; m_bond_after = after; }
    return err;
}
static void g5_bond_advance(void) {
    m_bond_peer = pm_next_peer_id_get(m_bond_peer);
    m_bond_stage = 1u;
}
static void g5_bond_pump(void) {
    if (!m_bond_started || m_bond_stage == 0u || m_bond_stage == 2u) return;
    if (!m_bond_done && ++m_bond_wait_ticks > 625u) { /* 5 s: nao trava o anuncio/DFU */
        g5_bond_finish();
        return;
    }
    if (m_bond_stage == 3u) { /* etiquetar bond recem-criado neste modo */
        if (pm_peer_data_bonding_load(m_bond_peer, &m_bond_data) != NRF_SUCCESS) {
            if (++m_bond_tag_retries > 625u) m_bond_stage = 0; /* tenta de novo no proximo boot */
            return;
        }
        memset(&m_bond_tag, 0, sizeof(m_bond_tag));
        m_bond_tag.magic = G5_BOND_TAG_MAGIC;
        m_bond_tag.mode = m_mode;
        m_bond_tag.hidden = 0u;
        m_bond_tag.addr_type = m_bond_data.peer_ble_id.id_addr_info.addr_type;
        memcpy(m_bond_tag.real_addr, m_bond_data.peer_ble_id.id_addr_info.addr, 6u);
        memcpy(m_bond_tag.real_irk, m_bond_data.peer_ble_id.id_info.irk, 16u);
        if (g5_bond_store_tag(G5_BOND_AFTER_TAG_DONE) != NRF_SUCCESS &&
            ++m_bond_tag_retries > 625u) m_bond_stage = 0;
        return;
    }
    while (m_bond_peer != PM_PEER_ID_INVALID) {
        uint16_t tag_len = (uint16_t)sizeof(m_bond_tag);
        if (pm_peer_data_bonding_load(m_bond_peer, &m_bond_data) != NRF_SUCCESS) {
            m_bond_peer = pm_next_peer_id_get(m_bond_peer);
            continue;
        }
        if (pm_peer_data_app_data_load(m_bond_peer, &m_bond_tag, &tag_len) != NRF_SUCCESS ||
            m_bond_tag.magic != G5_BOND_TAG_MAGIC ||
            m_bond_tag.mode < 1u || m_bond_tag.mode > 3u) {
            /* Bond antigo (<=0.41), sem etiqueta: assume o modo atual.
               Se ele era de outro modo, parear neste modo uma vez
               regrava o LTK e a etiqueta; os outros modos ganham
               registro proprio ao parear, sem excluir no Windows. */
            memset(&m_bond_tag, 0, sizeof(m_bond_tag));
            m_bond_tag.magic = G5_BOND_TAG_MAGIC;
            m_bond_tag.mode = m_mode;
            m_bond_tag.hidden = 0u;
            m_bond_tag.addr_type = m_bond_data.peer_ble_id.id_addr_info.addr_type;
            memcpy(m_bond_tag.real_addr, m_bond_data.peer_ble_id.id_addr_info.addr, 6u);
            memcpy(m_bond_tag.real_irk, m_bond_data.peer_ble_id.id_info.irk, 16u);
            if (g5_bond_store_tag(G5_BOND_AFTER_ADVANCE) == NRF_SUCCESS) return;
            return; /* ocupado: tenta de novo na proxima varredura */
        }
        if (m_bond_tag.mode == m_mode) {
            bool real_ok =
                m_bond_data.peer_ble_id.id_addr_info.addr_type == m_bond_tag.addr_type &&
                memcmp(m_bond_data.peer_ble_id.id_addr_info.addr, m_bond_tag.real_addr, 6u) == 0 &&
                memcmp(m_bond_data.peer_ble_id.id_info.irk, m_bond_tag.real_irk, 16u) == 0;
            if (!real_ok) { /* restaura a identidade real deste modo */
                m_bond_data.peer_ble_id.id_addr_info.addr_type = m_bond_tag.addr_type;
                memcpy(m_bond_data.peer_ble_id.id_addr_info.addr, m_bond_tag.real_addr, 6u);
                memcpy(m_bond_data.peer_ble_id.id_info.irk, m_bond_tag.real_irk, 16u);
                if (g5_bond_store_bonding(m_bond_tag.hidden ? G5_BOND_AFTER_UNHIDE_TAG
                                                            : G5_BOND_AFTER_ADVANCE) == NRF_SUCCESS)
                    return;
                return;
            }
            if (m_bond_tag.hidden) {
                m_bond_tag.hidden = 0u;
                if (g5_bond_store_tag(G5_BOND_AFTER_ADVANCE) == NRF_SUCCESS) return;
                return;
            }
            m_bond_peer = pm_next_peer_id_get(m_bond_peer);
            continue;
        }
        /* Bond de outro modo: esconder sem apagar (LTK e GATT ficam). */
        {
            uint8_t synth[6];
            static const uint8_t zero_irk[16] = {0};
            g5_bond_synthetic_addr(m_bond_tag.mode, m_bond_tag.real_addr, synth);
            bool hidden_ok =
                memcmp(m_bond_data.peer_ble_id.id_addr_info.addr, synth, 6u) == 0 &&
                memcmp(m_bond_data.peer_ble_id.id_info.irk, zero_irk, 16u) == 0;
            if (!m_bond_tag.hidden) { /* etiqueta primeiro: guarda a identidade real */
                m_bond_tag.hidden = 1u;
                if (g5_bond_store_tag(G5_BOND_AFTER_HIDE_BOND) == NRF_SUCCESS) return;
                return;
            }
            if (!hidden_ok) {
                memcpy(m_bond_data.peer_ble_id.id_addr_info.addr, synth, 6u);
                memset(m_bond_data.peer_ble_id.id_info.irk, 0, 16u);
                if (g5_bond_store_bonding(G5_BOND_AFTER_ADVANCE) == NRF_SUCCESS) return;
                return;
            }
            m_bond_peer = pm_next_peer_id_get(m_bond_peer);
            continue;
        }
    }
    g5_bond_finish();
}
static void g5_bond_reconcile_start(void) {
    m_bond_started = true;
    m_bond_done = false;
    m_bond_wait_ticks = 0;
    m_bond_peer = pm_next_peer_id_get(PM_PEER_ID_INVALID);
    m_bond_stage = 1u;
    g5_bond_pump();
}
static void g5_bond_pm_evt(pm_evt_t const * p_evt) {
    if (p_evt->evt_id == PM_EVT_CONN_SEC_SUCCEEDED &&
        p_evt->params.conn_sec_succeeded.procedure == PM_CONN_SEC_PROCEDURE_BONDING &&
        p_evt->peer_id != PM_PEER_ID_INVALID && m_bond_stage == 0u) {
        m_bond_peer = p_evt->peer_id;
        m_bond_tag_retries = 0;
        m_bond_stage = 3u;
        g5_bond_pump();
        return;
    }
    if ((p_evt->evt_id == PM_EVT_PEER_DATA_UPDATE_SUCCEEDED ||
         p_evt->evt_id == PM_EVT_PEER_DATA_UPDATE_FAILED) &&
        m_bond_stage == 2u &&
        ((p_evt->evt_id == PM_EVT_PEER_DATA_UPDATE_SUCCEEDED &&
          p_evt->params.peer_data_update_succeeded.token == m_bond_token) ||
         (p_evt->evt_id == PM_EVT_PEER_DATA_UPDATE_FAILED &&
          p_evt->params.peer_data_update_failed.token == m_bond_token))) {
        if (m_bond_after == G5_BOND_AFTER_HIDE_BOND) {
            /* etiqueta gravada: agora esconde a identidade no bond */
            uint8_t synth[6];
            g5_bond_synthetic_addr(m_bond_tag.mode, m_bond_tag.real_addr, synth);
            if (pm_peer_data_bonding_load(m_bond_peer, &m_bond_data) == NRF_SUCCESS) {
                memcpy(m_bond_data.peer_ble_id.id_addr_info.addr, synth, 6u);
                memset(m_bond_data.peer_ble_id.id_info.irk, 0, 16u);
                if (g5_bond_store_bonding(G5_BOND_AFTER_ADVANCE) == NRF_SUCCESS) return;
            }
            m_bond_stage = 1u; /* tenta de novo pelo caminho normal */
            g5_bond_pump();
            return;
        }
        if (m_bond_after == G5_BOND_AFTER_UNHIDE_TAG) {
            m_bond_tag.hidden = 0u;
            if (g5_bond_store_tag(G5_BOND_AFTER_ADVANCE) == NRF_SUCCESS) return;
            m_bond_stage = 1u;
            g5_bond_pump();
            return;
        }
        if (m_bond_after == G5_BOND_AFTER_TAG_DONE) {
            m_bond_stage = 0;
            return;
        }
        g5_bond_advance();
        g5_bond_pump();
    }
}
static void g5_mode_identity_apply(void) {
    ble_gap_addr_t addr;
    ble_gap_addr_t applied;
    if (m_factory_addr_valid) addr = m_factory_addr;
    else if (pm_id_addr_get(&addr) != NRF_SUCCESS) return;
    addr.addr_type = BLE_GAP_ADDR_TYPE_RANDOM_STATIC;
    addr.addr[0] ^= (uint8_t)(m_mode * 0x5Au);
    addr.addr[1] ^= (uint8_t)(m_mode * 0xA5u);
    addr.addr[5] |= 0xC0u; /* static random: bits altos 11 */
    /* 0.42: pelo Peer Manager e conferindo; se falhar, tenta de novo
       no proximo boot em vez de travar sem anuncio/DFU. */
    if (pm_id_addr_set(&addr) == NRF_SUCCESS &&
        pm_id_addr_get(&applied) == NRF_SUCCESS &&
        applied.addr_type == addr.addr_type &&
        memcmp(applied.addr, addr.addr, 6u) == 0) {
        NRF_LOG_INFO("G5 0.42 modo %u endereco aplicado", m_mode);
    } else {
        NRF_LOG_ERROR("G5 0.42 modo %u endereco NAO aplicado", m_mode);
    }
    for (uint8_t i = 0; i < 16u; i++)
        m_mode_irk.irk[i] = (uint8_t)(addr.addr[i % 6u] ^ (uint8_t)(0xA5u + i * 0x3Du + m_mode * 0x5Au));
    {
        pm_privacy_params_t privacy;
        memset(&privacy, 0, sizeof(privacy));
        privacy.privacy_mode = BLE_GAP_PRIVACY_MODE_OFF;
        privacy.private_addr_type = BLE_GAP_ADDR_TYPE_RANDOM_PRIVATE_RESOLVABLE;
        privacy.private_addr_cycle_s = 0;
        privacy.p_device_irk = &m_mode_irk;
        (void)pm_privacy_set(&privacy);
    }
}
static const char *g5_mode_name(void) {
    return (m_mode == G5_MODE_PS4) ? "Wireless Controller" :
           (m_mode == G5_MODE_XBOX) ? "Xbox Wireless Controller" : DEVICE_NAME;
}
/* Debug v7: log retido em RAM (sobrevive a reset, nao a corte de
 * energia). Magic valida o conteudo; sem magic = primeiro boot. */
typedef struct { uint32_t magic; uint32_t boots; uint32_t resetreas;
                 uint32_t disconnects; uint32_t last_disc_reason;
                 uint32_t connects; uint32_t latched_low;
                 uint32_t last_new_pin; } g5_debug_log_t;
static g5_debug_log_t m_dbg __attribute__((section(".noinit")));
#define G5_DBG_MAGIC 0x47354442u
static void g5_debug_init(void) {
    uint32_t rr = *(volatile uint32_t *)0x40000400u; /* POWER RESETREAS */
    if (m_dbg.magic != G5_DBG_MAGIC) {
        m_dbg.magic = G5_DBG_MAGIC; m_dbg.boots = 0;
        m_dbg.disconnects = 0; m_dbg.last_disc_reason = 0; m_dbg.connects = 0;
        m_dbg.latched_low = 0; m_dbg.last_new_pin = 0xFF;
    }
    m_dbg.boots++; m_dbg.resetreas = rr;
    *(volatile uint32_t *)0x40000400u = rr; /* limpa p/ proximo boot */
}                            /**< Handle of the current connection. */

/* ===== Log persistente v10 =====
 * Pedido dele: tudo que pressionar fica salvo dentro do controle e
 * depois e enviado para Muse. Anel append-only em flash
 * 0x70000-0x74FFF (5 paginas, abaixo do FDS/bonds em 0x75000 e longe
 * do app ~0x33800; DFU do app nao apaga essa regiao). Registro 8 B,
 * 2560 registros. Escrita via nrf_fstorage (backend SoftDevice, mesma
 * fila do FDS) logo apos a transicao: sobrevive a reset/desligar.
 * Desgaste: so apaga pagina ao dar a volta no anel (1 erase/pagina a
 * cada 2560 registros). Leitura: stream E0/E1/E2 na captura HID apos
 * as paginas debug (ultimos 256 registros, repete a cada ciclo).
 * Limpar: segurar pinos 12+13 (botoes fisicos 1+2) por 5 s. */
#define G5_LOG_QUEUE 64u
static uint32_t m_log_queue[G5_LOG_QUEUE][2];
static uint8_t m_log_q_head, m_log_q_tail; /* tail=escrita, head=leitura */
static uint32_t m_log_seq_next = 1;
static uint32_t m_log_head_slot = 0;
static uint32_t m_log_valid_count = 0;
static bool m_log_busy, m_log_ready, m_log_clearing;
static uint8_t m_log_clear_page;
static uint32_t m_log_stage[64]; /* ate 32 registros por escrita */
static uint8_t m_log_stage_records;
static uint32_t m_scan_tick;
static void g5_log_flush(void);
static void g5_log_ble_pump(void); /* v12 */
static void g5_log_evt_handler(nrf_fstorage_evt_t *p_evt) {
    m_log_busy = false;
    if (m_log_clearing) {
        if (p_evt->result != NRF_SUCCESS) { m_log_clearing = false; return; }
        m_log_clear_page++;
        if (m_log_clear_page >= G5_LOG_PAGES) {
            m_log_clearing = false; m_log_head_slot = 0;
            m_log_valid_count = 0; m_log_seq_next = 1;
        }
        return;
    }
    if (p_evt->id == NRF_FSTORAGE_EVT_WRITE_RESULT &&
        p_evt->result == NRF_SUCCESS) {
        m_log_head_slot = (m_log_head_slot + m_log_stage_records) % G5_LOG_SLOTS;
        m_log_valid_count += m_log_stage_records;
        if (m_log_valid_count > G5_LOG_SLOTS) m_log_valid_count = G5_LOG_SLOTS;
        m_log_q_head = (uint8_t)((m_log_q_head + m_log_stage_records) % G5_LOG_QUEUE);
    } else if (p_evt->id == NRF_FSTORAGE_EVT_ERASE_RESULT &&
               p_evt->result != NRF_SUCCESS) {
        /* pagina nao apagou: pula para a proxima pagina no proximo flush */
        m_log_head_slot = ((m_log_head_slot / 512u) + 1u) % G5_LOG_PAGES * 512u;
    }
    m_log_stage_records = 0;
}
NRF_FSTORAGE_DEF(nrf_fstorage_t m_log_fs) = {
    .evt_handler = g5_log_evt_handler,
    .start_addr = G5_LOG_FLASH_BASE,
    .end_addr = G5_LOG_FLASH_BASE + G5_LOG_PAGES * G5_LOG_PAGE_SIZE - 1u,
};
/* 0.41: persistencia do modo (apaga a pagina e grava 1 registro;
   so reinicia depois do evento de escrita confirmar). */
static void g5_mode_fs_evt(nrf_fstorage_evt_t *p_evt);
NRF_FSTORAGE_DEF(nrf_fstorage_t m_mode_fs) = {
    .evt_handler = g5_mode_fs_evt,
    .start_addr = G5_MODE_FLASH_BASE,
    .end_addr = G5_MODE_FLASH_BASE + 4095u,
};
static void g5_mode_fs_evt(nrf_fstorage_evt_t *p_evt) {
    if (!m_mode_pending) return;
    if (p_evt->result != NRF_SUCCESS) {
        m_mode_pending = 0; m_mode_write_stage = 0; return;
    }
    if (m_mode_write_stage == 4u) { /* pagina apagada: grava */
        m_mode_record[0] = G5_MODE_MAGIC;
        m_mode_record[1] = m_mode_pending;
        m_mode_record[2] = ~m_mode_record[1];
        m_mode_record[3] = G5_MODE_MAGIC ^ m_mode_record[1] ^ 0xA5A5A5A5u;
        m_mode_write_stage = 3u; /* pump tenta de novo se a fila recusar */
    } else if (m_mode_write_stage == 2u) { /* gravado: reinicia no modo */
        m_mode_pending = 0; m_mode_write_stage = 0;
        sd_nvic_SystemReset();
        for (;;) { }
    }
}
static void g5_mode_request(uint8_t mode) {
    if (mode < 1u || mode > 3u || m_mode_pending) return;
    if (mode == m_mode) { /* ja esta no modo: reinicia p/ confirmar */
        sd_nvic_SystemReset();
        for (;;) { }
    }
    if (!m_mode_fs_ready) return; /* sem flash pronta, nao finge trocar */
    m_mode_pending = mode;
    m_mode_write_stage = 1u;
}
static void g5_mode_persist_pump(void) {
    if (!m_mode_pending) return;
    if (m_mode_write_stage == 1u) {
        if (nrf_fstorage_erase(&m_mode_fs, G5_MODE_FLASH_BASE, 1, NULL) == NRF_SUCCESS)
            m_mode_write_stage = 4u;
    } else if (m_mode_write_stage == 3u) {
        if (nrf_fstorage_write(&m_mode_fs, G5_MODE_FLASH_BASE,
                m_mode_record, sizeof(m_mode_record), NULL) == NRF_SUCCESS)
            m_mode_write_stage = 2u;
    }
}
static void g5_log_queue_rec(uint8_t type, uint8_t pin) {
    if (!m_log_ready || m_log_clearing) return;
    uint8_t next = (uint8_t)((m_log_q_tail + 1u) % G5_LOG_QUEUE);
    if (next == m_log_q_head) return; /* fila cheia: descarta o novo */
    m_log_queue[m_log_q_tail][0] = m_log_seq_next++;
    m_log_queue[m_log_q_tail][1] = g5_log_encode_data(type, pin, m_scan_tick);
    m_log_q_tail = next;
}
/* v26: registro com pin + tick livre (toque bruto tipos 14/15) */
static void __attribute__((unused)) g5_log_queue_raw_pin(uint8_t type, uint8_t pin, uint32_t tick_field) {
    if (!m_log_ready || m_log_clearing) return;
    uint8_t next = (uint8_t)((m_log_q_tail + 1u) % G5_LOG_QUEUE);
    if (next == m_log_q_head) return;
    m_log_queue[m_log_q_tail][0] = m_log_seq_next++;
    m_log_queue[m_log_q_tail][1] = g5_log_encode_data(type, pin, tick_field);
    m_log_q_tail = next;
}
/* v22: registro com tick livre (byte UART no campo tick, tipo 11) */
static void g5_log_queue_raw(uint8_t type, uint32_t tick_field) {
    if (!m_log_ready || m_log_clearing) return;
    uint8_t next = (uint8_t)((m_log_q_tail + 1u) % G5_LOG_QUEUE);
    if (next == m_log_q_head) return;
    m_log_queue[m_log_q_tail][0] = m_log_seq_next++;
    m_log_queue[m_log_q_tail][1] = g5_log_encode_data(type, 0u, tick_field);
    m_log_q_tail = next;
}
static bool g5_log_page_erased(uint32_t page) {
    const uint32_t *w = (const uint32_t *)(G5_LOG_FLASH_BASE + page * G5_LOG_PAGE_SIZE);
    for (uint32_t i = 0; i < G5_LOG_PAGE_SIZE / 4u; i++)
        if (w[i] != 0xFFFFFFFFu) return false;
    return true;
}
static void g5_log_flush(void) {
    if (!m_log_ready || m_log_busy) return;
    if (m_log_clearing) {
        m_log_busy = true;
        if (nrf_fstorage_erase(&m_log_fs,
                G5_LOG_FLASH_BASE + m_log_clear_page * G5_LOG_PAGE_SIZE,
                1, NULL) != NRF_SUCCESS) m_log_busy = false;
        return;
    }
    if (m_log_q_head == m_log_q_tail) return;
    uint32_t slot_in_page = m_log_head_slot % 512u;
    if (slot_in_page == 0u && !g5_log_page_erased(m_log_head_slot / 512u)) {
        m_log_busy = true;
        if (nrf_fstorage_erase(&m_log_fs,
                G5_LOG_FLASH_BASE + (m_log_head_slot / 512u) * G5_LOG_PAGE_SIZE,
                1, NULL) != NRF_SUCCESS) m_log_busy = false;
        return;
    }
    uint32_t avail = (m_log_q_tail + G5_LOG_QUEUE - m_log_q_head) % G5_LOG_QUEUE;
    uint32_t run = 512u - slot_in_page;
    if (run > avail) run = avail;
    if (run > 32u) run = 32u;
    for (uint32_t i = 0; i < run; i++) {
        uint8_t idx = (uint8_t)((m_log_q_head + i) % G5_LOG_QUEUE);
        m_log_stage[i*2] = m_log_queue[idx][0];
        m_log_stage[i*2+1] = m_log_queue[idx][1];
    }
    m_log_stage_records = (uint8_t)run;
    m_log_busy = true;
    if (nrf_fstorage_write(&m_log_fs,
            G5_LOG_FLASH_BASE + m_log_head_slot * G5_LOG_RECORD_SIZE,
            m_log_stage, run * G5_LOG_RECORD_SIZE, NULL) != NRF_SUCCESS) {
        m_log_busy = false; m_log_stage_records = 0;
    }
}
static void g5_log_init(void) {
    if (nrf_fstorage_init(&m_log_fs, &nrf_fstorage_sd, NULL) != NRF_SUCCESS)
        return;
    const uint32_t *slots = (const uint32_t *)G5_LOG_FLASH_BASE;
    uint32_t max_seq = 0;
    int32_t head = g5_log_find_head(slots, G5_LOG_SLOTS, &max_seq);
    uint32_t valid = 0;
    for (uint32_t i = 0; i < G5_LOG_SLOTS; i++) {
        g5_log_rec_t r;
        if (g5_log_decode(&slots[i*2], &r)) valid++;
    }
    m_log_valid_count = valid;
    m_log_seq_next = max_seq + 1u;
    m_log_head_slot = (head < 0) ? 0u : ((uint32_t)head + 1u) % G5_LOG_SLOTS;
    /* slot seguinte ocupado fora de inicio de pagina = escrita rasgada:
       pula p/ proxima pagina (apagada no flush) */
    if (head >= 0 && (m_log_head_slot % 512u) != 0u &&
        slots[m_log_head_slot*2] != 0xFFFFFFFFu)
        m_log_head_slot = ((m_log_head_slot / 512u) + 1u) % G5_LOG_PAGES * 512u;
    m_log_ready = true;
    g5_log_queue_rec(1u, (uint8_t)(m_dbg.resetreas & 0x1Fu)); /* boot */
}
/* Stream de leitura: ultimos 256 registros, 3 relatorios/registro:
 * d[5]=0xE0|chunk, payload em d[6],d[3],d[4] (3 bytes/chunk, bytes do
 * registro little-endian; chunk2 traz byte6,byte7,checksum xor). */
static bool m_log_streaming;
static uint32_t m_log_stream_slot, m_log_stream_left;
static uint8_t m_log_stream_chunk;
static uint32_t m_log_stream_words[2];
static void g5_log_stream_start(void) {
    uint32_t count = m_log_valid_count > 256u ? 256u : m_log_valid_count;
    m_log_stream_left = count;
    m_log_stream_slot = (m_log_head_slot + G5_LOG_SLOTS - count) % G5_LOG_SLOTS;
    m_log_stream_chunk = 0;
    m_log_streaming = count > 0u;
}

static void advertising_start(bool erase_bonds);                                    /**< Forward declaration of advertising start function */

// YOUR_JOB: Use UUIDs for service(s) used in your application.
static ble_uuid_t m_adv_uuids[] = {{BLE_UUID_HUMAN_INTERFACE_DEVICE_SERVICE, BLE_UUID_TYPE_BLE},{BLE_UUID_DEVICE_INFORMATION_SERVICE, BLE_UUID_TYPE_BLE}};
BLE_HIDS_DEF(m_hids, NRF_SDH_BLE_TOTAL_LINK_COUNT, 16, 8); /* 0.41: maior entrada (Xbox 16) + saida rumble Xbox (8) */
BLE_BAS_DEF(m_bas);
APP_TIMER_DEF(m_scan_timer_id);
static g5_zones_t m_zones; static g5_charge_t m_charge; static uint8_t m_last_report[16]; static uint8_t m_last_len; static bool m_have_last; /* 0.41: relatorio por modo */
/* 0.43: bateria real. Amostra lenta (1x/s no scan, longe do
   saturado do B+): 8 leituras do AIN7, media central, EMA leve
   sobre o bruto. BAS so atualiza quando a porcentagem muda.
   Log tipo 10 (calibracao/polaridade): pin = percent/4,
   tick_field = raw_filtrado[0:10] | pino29_cru<<10 |
   charging_debounce<<11 | percent<<12. Grava na 1a leitura e
   quando bruto muda >=4, porcentagem muda ou pino29 muda;
   sem inundar a flash. LEDs de nivel nos bits0..3 do A6 por
   5 s apos o gradiente de boot e ao plugar/desplugar (pino29
   muda), sem brigar o tempo todo com a indicacao do chip USB. */
static uint16_t m_batt_raw;
static uint8_t m_batt_percent = 100u;
static bool m_batt_valid;
static uint32_t m_batt_led_until = 1125u; /* gradiente 500 + 5 s */
static void g5_battery_sample(bool log_it, bool update_bas) {
    /* BATERIA_CAL_045: canal fechado pelo log da 0.44: AIN7 com
       referencia interna, raw 552 carregando = 65%. So esse burst
       a cada segundo (sem varrer AIN5/AIN6/AIN7_VDD). BAS real:
       atualiza em toda amostra valida e ao conectar, nao so
       quando a pct muda (na 0.44 o BAS leu 100% com pct 65 no
       log). Log tipo 8 sub0 = AIN7_INT, sub1 = pct aplicada no
       BAS (plausivel=1 se ble_bas_battery_level_update == 0).
       Leitura implausivel mantem a ultima valida, sem BAS 0%. */
    uint16_t samples[8];
    g5_hw_saadc_burst(G5_SAADC_CH_VBAT, false, samples);
    uint16_t raw = g5_battery_trimmed_mean(samples); /* AIN7_INT */
    bool plausivel = raw >= G5_BATT_RAW_PLAUSIBLE_MIN &&
                     raw <= G5_BATT_RAW_PLAUSIBLE_MAX;
    uint16_t filt = plausivel ? (m_batt_valid ?
        (uint16_t)(((uint32_t)m_batt_raw * 3u + raw + 2u) / 4u) : raw)
        : m_batt_raw;
    uint8_t pct = plausivel ? g5_battery_percent_from_raw(filt) : m_batt_percent;
    bool pin = g5_hw_charge_pin();
    uint32_t bas_err = 0;
    if (plausivel) {
        m_batt_raw = filt; m_batt_percent = pct; m_batt_valid = true;
        if (update_bas)
            bas_err = ble_bas_battery_level_update(&m_bas, pct, m_conn_handle);
    }
    static bool logged_once;
    static uint16_t last_raw;
    static uint8_t last_logged_pct;
    static bool last_logged_pin;
    int d = (int)raw - (int)last_raw; if (d < 0) d = -d;
    bool mudou = !logged_once || pct != last_logged_pct ||
                 pin != last_logged_pin || d >= 4;
    if (log_it && mudou) {
        if (logged_once && pin != last_logged_pin)
            m_batt_led_until = m_scan_tick + 625u;
        logged_once = true; last_raw = raw;
        last_logged_pct = pct; last_logged_pin = pin;
        g5_log_queue_raw_pin(8u, 0u,
            (uint32_t)raw | (pin ? (1u << 10) : 0u) |
            (m_charge.charging ? (1u << 11) : 0u) |
            ((uint32_t)pct << 12) | (plausivel ? (1u << 19) : 0u));
        g5_log_queue_raw_pin(8u, 1u,
            (uint32_t)pct | (pin ? (1u << 10) : 0u) |
            (m_charge.charging ? (1u << 11) : 0u) |
            ((uint32_t)pct << 12) |
            ((plausivel && bas_err == 0u) ? (1u << 19) : 0u));
    }
}


/**@brief Handler for shutdown preparation.
 *
 * @details During shutdown procedures, this function will be called at a 1 second interval
 *          untill the function returns true. When the function returns true, it means that the
 *          app is ready to reset to DFU mode.
 *
 * @param[in]   event   Power manager event.
 *
 * @retval  True if shutdown is allowed by this power manager handler, otherwise false.
 */
static bool app_shutdown_handler(nrf_pwr_mgmt_evt_t event)
{
    switch (event)
    {
        case NRF_PWR_MGMT_EVT_PREPARE_DFU:
            /* 0.43: DFU com bateria critica e sem carga espera
               (power manager pergunta de novo a cada 1 s): plugar
               o cabo libera; segurar o botao fisico 4 (P0.15)
               forca, p/ calibracao provisoria errada nunca travar
               a atualizacao que corrigiria ela. */
            if (m_batt_valid && m_batt_percent <= G5_BATT_DFU_MIN_PERCENT &&
                !m_charge.charging && (g5_hw_gpio_in() & (1u << 15))) {
                static bool dfu_low_logged;
                if (!dfu_low_logged) {
                    dfu_low_logged = true;
                    g5_log_queue_raw_pin(8u, 0u,
                        (uint32_t)m_batt_raw | (g5_hw_charge_pin() ? (1u << 10) : 0u) |
                        ((uint32_t)m_batt_percent << 12) | (1u << 19));
                }
                NRF_LOG_WARNING("DFU adiado: bateria %u%% sem carga", m_batt_percent);
                return false;
            }
            NRF_LOG_INFO("Power management wants to reset to DFU mode.");
            // YOUR_JOB: Get ready to reset into DFU mode
            //
            // If you aren't finished with any ongoing tasks, return "false" to
            // signal to the system that reset is impossible at this stage.
            //
            // Here is an example using a variable to delay resetting the device.
            //
            // if (!m_ready_for_reset)
            // {
            //      return false;
            // }
            // else
            //{
            //
            //    // Device ready to enter
            //    uint32_t err_code;
            //    err_code = sd_softdevice_disable();
            //    APP_ERROR_CHECK(err_code);
            //    err_code = app_timer_stop_all();
            //    APP_ERROR_CHECK(err_code);
            //}
            break;

        default:
            // YOUR_JOB: Implement any of the other events available from the power management module:
            //      -NRF_PWR_MGMT_EVT_PREPARE_SYSOFF
            //      -NRF_PWR_MGMT_EVT_PREPARE_WAKEUP
            //      -NRF_PWR_MGMT_EVT_PREPARE_RESET
            return true;
    }

    NRF_LOG_INFO("Power management allowed to reset to DFU mode.");
    return true;
}

//lint -esym(528, m_app_shutdown_handler)
/**@brief Register application shutdown handler with priority 0.
 */
NRF_PWR_MGMT_HANDLER_REGISTER(app_shutdown_handler, 0);


static void buttonless_dfu_sdh_state_observer(nrf_sdh_state_evt_t state, void * p_context)
{
    if (state == NRF_SDH_EVT_STATE_DISABLED)
    {
        // Softdevice was disabled before going into reset. Inform bootloader to skip CRC on next boot.
        nrf_power_gpregret2_set(BOOTLOADER_DFU_SKIP_CRC);

        //Go to system off.
        nrf_pwr_mgmt_shutdown(NRF_PWR_MGMT_SHUTDOWN_GOTO_SYSOFF);
    }
}

/* nrf_sdh state observer. */
NRF_SDH_STATE_OBSERVER(m_buttonless_dfu_state_obs, 0) =
{
    .handler = buttonless_dfu_sdh_state_observer,
};


static void advertising_config_get(ble_adv_modes_config_t * p_config)
{
    memset(p_config, 0, sizeof(ble_adv_modes_config_t));

    p_config->ble_adv_fast_enabled  = true;
    p_config->ble_adv_fast_interval = APP_ADV_INTERVAL;
    p_config->ble_adv_fast_timeout  = APP_ADV_DURATION;
}


static void disconnect(uint16_t conn_handle, void * p_context)
{
    UNUSED_PARAMETER(p_context);

    ret_code_t err_code = sd_ble_gap_disconnect(conn_handle, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
    if (err_code != NRF_SUCCESS)
    {
        NRF_LOG_WARNING("Failed to disconnect connection. Connection handle: %d Error: %d", conn_handle, err_code);
    }
    else
    {
        NRF_LOG_DEBUG("Disconnected connection handle %d", conn_handle);
    }
}



// YOUR_JOB: Update this code if you want to do anything given a DFU event (optional).
/**@brief Function for handling dfu events from the Buttonless Secure DFU service
 *
 * @param[in]   event   Event from the Buttonless Secure DFU service.
 */
static void ble_dfu_evt_handler(ble_dfu_buttonless_evt_type_t event)
{
    switch (event)
    {
        case BLE_DFU_EVT_BOOTLOADER_ENTER_PREPARE:
        {
            NRF_LOG_INFO("Device is preparing to enter bootloader mode.");

            // Prevent device from advertising on disconnect.
            ble_adv_modes_config_t config;
            advertising_config_get(&config);
            config.ble_adv_on_disconnect_disabled = true;
            ble_advertising_modes_config_set(&m_advertising, &config);

            // Disconnect all other bonded devices that currently are connected.
            // This is required to receive a service changed indication
            // on bootup after a successful (or aborted) Device Firmware Update.
            uint32_t conn_count = ble_conn_state_for_each_connected(disconnect, NULL);
            NRF_LOG_INFO("Disconnected %d links.", conn_count);
            break;
        }

        case BLE_DFU_EVT_BOOTLOADER_ENTER:
            // YOUR_JOB: Write app-specific unwritten data to FLASH, control finalization of this
            //           by delaying reset by reporting false in app_shutdown_handler
            NRF_LOG_INFO("Device will enter bootloader mode.");
            break;

        case BLE_DFU_EVT_BOOTLOADER_ENTER_FAILED:
            NRF_LOG_ERROR("Request to enter bootloader mode failed asynchroneously.");
            // YOUR_JOB: Take corrective measures to resolve the issue
            //           like calling APP_ERROR_CHECK to reset the device.
            break;

        case BLE_DFU_EVT_RESPONSE_SEND_ERROR:
            NRF_LOG_ERROR("Request to send a response to client failed.");
            // YOUR_JOB: Take corrective measures to resolve the issue
            //           like calling APP_ERROR_CHECK to reset the device.
            APP_ERROR_CHECK(false);
            break;

        default:
            NRF_LOG_ERROR("Unknown event from ble_dfu_buttonless.");
            break;
    }
}


/**@brief Callback function for asserts in the SoftDevice.
 *
 * @details This function will be called in case of an assert in the SoftDevice.
 *
 * @warning This handler is an example only and does not fit a final product. You need to analyze
 *          how your product is supposed to react in case of Assert.
 * @warning On assert from the SoftDevice, the system can only recover on reset.
 *
 * @param[in] line_num   Line number of the failing ASSERT call.
 * @param[in] file_name  File name of the failing ASSERT call.
 */
void assert_nrf_callback(uint16_t line_num, const uint8_t * p_file_name)
{
    app_error_handler(DEAD_BEEF, line_num, p_file_name);
}


/**@brief Function for handling Peer Manager events.
 *
 * @param[in] p_evt  Peer Manager event.
 */
static void pm_evt_handler(pm_evt_t const * p_evt)
{
    if (p_evt->evt_id == PM_EVT_CONN_SEC_CONFIG_REQ)
    {
        /* G5: permitir re-parear mesmo com bond antigo guardado. Sem isto
           (padrao allow_repairing=false), se o PC/celular apagar o
           pareamento e tentar parear de novo, o controle recusa e o
           Windows mostra erro de driver. */
        pm_conn_sec_config_t config = { .allow_repairing = true };
        pm_conn_sec_config_reply(p_evt->conn_handle, &config);
    }
    g5_bond_pm_evt(p_evt); /* 0.42: etiqueta/reconcilia bonds por modo */
    pm_handler_on_pm_evt(p_evt);
    pm_handler_flash_clean(p_evt);
}


/**@brief Function for the Timer initialization.
 *
 * @details Initializes the timer module. This creates and starts application timers.
 */

static void scan_timeout_handler(void * p_context)
{
    (void)p_context;
    g5_hw_power_hold_reassert(); /* v22: reafirma P0.30 alto, PIN_CNF=3 original */
    uint32_t gpio = g5_hw_gpio_in();
    /* 0.37: segurar Home sozinho por 3 s desliga. 0.41: Home+1/2/3
       por 5 s troca de modo (grava e reinicia); Home+4 reservado.
       Com numero junto, o desligar de 3 s NAO dispara (senao nunca
       chegaria aos 5 s). Botoes fisicos 1-4 = pinos 12-15. */
    { static uint16_t home_hold, combo_hold; static uint8_t combo_mode;
      bool home = !(gpio & (1u<<28));
      uint8_t num = 0, num_count = 0;
      for (uint8_t i = 0; i < 4u; i++)
          if (!(gpio & (1u << (12u + i)))) { num = (uint8_t)(i + 1u); num_count++; }
      m_mode_combo_active = home && num_count >= 1u;
      if (home && num_count == 1u && num <= 3u) {
          home_hold = 0;
          if (combo_mode != num) { combo_mode = num; combo_hold = 0; }
          if (++combo_hold >= 625u) { combo_hold = 0; g5_mode_request(combo_mode); }
      } else {
          combo_hold = 0; combo_mode = 0;
          if (home && num_count == 0u) {
              if (++home_hold >= 375u) g5_hw_power_off();
          } else home_hold = 0;
      }
      /* 0.41: 30 s sem conexao desliga sozinho (3750 varreduras
         de 8 ms desde ligar ou desde desconectar); conectar ou
         estar gravando a troca de modo zera o contador. */
      { static uint16_t no_conn_hold;
        if (m_ble_connected || m_mode_pending || !m_bond_done) no_conn_hold = 0; /* 0.42 */
        else if (++no_conn_hold >= 3750u) g5_hw_power_off(); }
      g5_mode_persist_pump(); g5_bond_pump(); } /* 0.42 */
    /* 0.35 B+ prioridade + sem fantasma: ler o trackpad em TODA
       varredura de 8 ms, como a v15; nunca pular I2C. Amostra
       saturada 512,512 (B+) so e ignorada na decisao e solta a
       zona (relatorio neutro e enviado, para o clique nao ficar
       preso/fantasma). P0.30 reafirmado acima, A6/LED e UART
       seguem no ritmo normal. Causa eletrica segue nao provada. */
    g5_touch_t touch; g5_hw_touch_read(&touch);
    /* 0.39 B+ de fato: apertar B+ produz assinatura saturada
       (x/y no teto, z=158, raw0=0x23 nos logs) e derrubava o
       controle. P0.21 esta desconectado/sem pull; B+ e lido
       dessa assinatura, com debounce de 2 amostras. Sem log em
       flash, sem relatorio forcado e sem I2C em tempestade
       nesse estado: era a combinacao que so existia no B+. */
    static uint8_t sat_count, unsat_count;
    static bool bplus_held;
    static uint32_t sat_last_tick;
    if (touch.saturated) {
        sat_last_tick = m_scan_tick;
        unsat_count = 0;
        if (sat_count < 2u) sat_count++;
        if (sat_count >= 2u) bplus_held = true;
    } else {
        sat_count = 0;
        if (unsat_count < 2u) unsat_count++;
        if (unsat_count >= 2u) bplus_held = false;
    }
    g5_zone_id_t zone = g5_zones_update(&m_zones, &touch); /* 0.35 saturado limpa latch */
    (void)g5_charge_update(&m_charge, g5_hw_charge_pin());
    g5_report_state_t st;
    /* v7: filtro do analogico (media movel + histerese) */
    static g5_stick_filter_t fx, fy;
    st.stick_x = g5_stick_filter_update(&fx, g5_hw_saadc_read(G5_SAADC_CH_STICK_X));
    st.stick_y = g5_stick_filter_update(&fy, g5_hw_saadc_read(G5_SAADC_CH_STICK_Y));
    /* v26 diagnostica: botao 18 (bit17/setor X) nascia preso ao
       conectar e os setores nao ativavam; sem botao de setor e sem
       coordenada no relatorio ate calibrar pelo log bruto (14/15).
       zone continua calculada so p/ registrar no log. */
    st.touch_x = (touch.pressed && zone != G5_ZONE_NONE) ? g5_touch_to_report_byte(touch.x) : 128; /* 0.38 sem fantasma */
    st.touch_y = (touch.pressed && zone != G5_ZONE_NONE) ? g5_touch_to_report_byte(touch.y) : 128;
    /* 0.27: setores de volta, um botao so, toque real z>=32. */
    st.buttons = g5_scan_buttons(gpio) | g5_zone_button_mask(zone) | (bplus_held ? (1u<<27) : 0u); /* 0.39 B+ joy28 */
    if (m_mode_combo_active) st.buttons &= ~((1u<<12)|(0xFu<<20)); /* 0.41: combo nao vaza p/ o host */
    /* v10 log persistente: transicoes de pinos monitorados com
       debounce de 2 varreduras (16 ms); estado inicial e linha de
       base (pino preso nao vira press). 16/17/25 so apos varredura
       de LEDs (antes sao saidas). Zona/carga tambem registram. */
    m_scan_tick++;
    /* 0.43: bateria 1x/s, nunca no saturado do B+ nem logo apos ele */
    if (m_scan_tick >= 125u && (m_scan_tick % 125u) == 0u &&
        !touch.saturated && (m_scan_tick - sat_last_tick) > 125u)
        g5_battery_sample(true, true);
    /* 0.46 GRADIENTE_FLUIDO_046: sequencia de cores ao ligar
       (arco-iris R->amarelo->G->ciano->B e fade p/ a cor do
       modo em 500 ticks = 4 s). O duty antigo 0..3 com periodo
       de 4 ticks (32 ms) quantizava a transicao em 4 degraus e
       piscava; agora duty 0..16 interpolado a cada tick e
       sigma-delta por canal, que espalha os pulsos no tempo
       (sem periodo fixo de PWM), A6 a cada tick so durante a
       sequencia. Termina na cor do modo: padrao CIANO
       (G+B=0x30) 0.46 PADRAO_CIANO_046, PS4 AZUL (0x20), Xbox
       VERDE (0x10). Na fila ate terminar mesmo se conectar no
       meio; ao terminar, conectado = cor do modo fixa,
       desconectado = cor do modo piscando (0,5 s), inclusive
       apos desconexao rapida: m_ble_connected limpa no evento.
       Sem conexao por 30 s o controle desliga sozinho. */
    if (m_scan_tick < 500u || (m_scan_tick % 13u) == 0u)
        {
          uint8_t led;
          uint8_t cor_modo = (m_mode == G5_MODE_PS4) ? 0x20u :
                             (m_mode == G5_MODE_XBOX) ? 0x10u : 0x30u /* 0.46 ciano */;
          if (m_scan_tick < 500u) {
              static const uint8_t kf[5][3] = {{16,0,0},{16,16,0},{0,16,0},{0,16,16},{0,0,16}}; /* R,G,B */
              static uint8_t acc[3]; /* sigma-delta por canal */
              uint8_t fim[3] = { (uint8_t)((cor_modo & 0x40u) ? 16u : 0u),
                                 (uint8_t)((cor_modo & 0x10u) ? 16u : 0u),
                                 (uint8_t)((cor_modo & 0x20u) ? 16u : 0u) };
              uint32_t pos = m_scan_tick * 5u; /* 5 segmentos em 500 ticks */
              uint32_t seg = pos / 500u; if (seg > 4u) seg = 4u;
              uint32_t rem = pos % 500u; /* 0..499 dentro do segmento */
              const uint8_t *pa = kf[seg];
              const uint8_t *pb = (seg < 4u) ? kf[seg + 1u] : fim;
              led = 0u;
              for (int c = 0; c < 3; c++) {
                  uint32_t duty = ((uint32_t)pa[c] * (500u - rem) +
                                   (uint32_t)pb[c] * rem + 250u) / 500u; /* 0..16 */
                  acc[c] = (uint8_t)(acc[c] + duty);
                  if (acc[c] >= 16u) {
                      acc[c] = (uint8_t)(acc[c] - 16u);
                      led |= (c == 0) ? 0x40u : (c == 1) ? 0x10u : 0x20u;
                  }
              }
          } else {
              led = cor_modo;
              if (!m_ble_connected && ((m_scan_tick / 62u) & 1u)) led = 0u; /* pisca desconectado */
              if (m_batt_valid && m_scan_tick < m_batt_led_until)
                  led |= g5_battery_led_mask(m_batt_percent, ((m_scan_tick / 62u) & 1u) == 0u); /* 0.43 nivel */
          }
          if (!(gpio & (1u<<28))) led |= 0x08u; /* Home soma 4o LED */
          g5_hw_usb_a6_periodic_led(led); }
    {
        static bool log_started;
        static uint32_t log_stable, log_candidate;
        static uint8_t log_cand_count;
        static g5_zone_id_t log_zone;
        static bool log_charge;
        static uint16_t clear_hold;
        uint32_t mon = 0;
        for (size_t i = 0; i < g5_button_pin_count; i++)
            mon |= (1u << g5_button_pins[i].pin);
        mon |= (1u<<8)|(1u<<9)|(1u<<10)|(1u<<11);
        /* v12: log monitora tambem pinos sem nome (0,1,16,17,25,31):
           B+/mode/bateria/turbo nao geravam press porque nao estavam
           na mascara; D9=31 na captura v11. 16/17/25 so apos varredura
           de LEDs (antes sao saidas da varredura). */
        mon = 0xFFFFFFFFu & ~((1u<<2)|(1u<<3)|(1u<<16)|(1u<<17)|(1u<<18)|(1u<<19)|(1u<<20)|(1u<<21)|(1u<<25)|(1u<<30)); /* 0.39: sem 21/B+ desconectado */
        uint32_t pressed = (~gpio) & mon;
        if (!log_started) {
            log_started = true; log_stable = pressed; log_candidate = pressed;
            log_zone = zone; log_charge = m_charge.charging;
        }
        if (pressed == log_candidate) {
            if (log_cand_count < 2u) log_cand_count++;
        } else { log_candidate = pressed; log_cand_count = 1; }
        if (log_cand_count >= 2u && log_candidate != log_stable) {
            uint32_t changed = log_candidate ^ log_stable;
            for (int i = 0; i < 32; i++) if (changed & (1u << i))
                g5_log_queue_rec((log_candidate & (1u << i)) ? 2u : 3u, (uint8_t)i);
            log_stable = log_candidate;
        }
        if (zone != log_zone) {
            if (log_zone != G5_ZONE_NONE) g5_log_queue_rec(5u, (uint8_t)log_zone);
            if (zone != G5_ZONE_NONE) g5_log_queue_rec(4u, (uint8_t)zone);
            log_zone = zone;
        }
        /* 0.35: sem log periodico de toque/heartbeat/snapshot no caminho quente; so transicoes. */
        if (m_charge.charging != log_charge) {
            log_charge = m_charge.charging;
            g5_log_queue_rec(9u, log_charge ? 1u : 0u);
        }
        /* limpar log: segurar pinos 12+13 por 5 s */
        if ((pressed & ((1u<<12)|(1u<<13))) == ((1u<<12)|(1u<<13))) {
            if (++clear_hold >= 625u && !m_log_clearing && !m_log_busy) {
                clear_hold = 0; m_log_clearing = true; m_log_clear_page = 0;
                m_log_q_head = m_log_q_tail = 0;
            }
        } else clear_hold = 0;
        /* v25: parser A7 7A do chip USB (baud fixo 115200, CRC8).
           Estado virtual vira select/start/mode/L4/R4 no relatorio;
           log tipo 13 so quando o estado muda (sem inundar). Sem
           frame valido por ~500 ms, limpa p/ nao travar botao. */
        {
            static g5_usb_parser_t usb_parser;
            static uint16_t usb_state, usb_logged;
            static uint32_t usb_last_tick;
            uint8_t ub[64];
            unsigned un = g5_hw_uart_rx_read(ub, sizeof(ub));
            for (unsigned ui = 0; ui < un; ui++) {
                if (g5_usb_parser_feed(&usb_parser, ub[ui])) {
                    usb_state = usb_parser.virtual_state;
                    usb_last_tick = m_scan_tick;
                    if (usb_state != usb_logged) {
                        usb_logged = usb_state;
                        g5_log_queue_raw(13u, usb_state);
                    }
                }
            }
            /* 0.27 clique longo: estado virtual persiste ate o proximo frame
               (chip pode so mandar na mudanca); sem timeout de 500 ms. */
            (void)usb_last_tick;
            st.buttons |= g5_virtual_button_mask(usb_state);
        }
        if (!m_mode_pending && !touch.pressed && zone == G5_ZONE_NONE && !bplus_held && (m_scan_tick - sat_last_tick) > 250u && (m_scan_tick % 125u) == 0u) g5_log_flush(); /* 0.39: flash longe do B+ (2 s) */
        g5_log_ble_pump();
    }
    /* v7: filtro do direcional com calibracao de pino preso no boot
       (captura v6: baixo/esquerda presos em nivel baixo, hat travado
       em 6). Diagnostico d[5] agora usa a mascara do nucleo: antes a
       expressao (!(gpio>>pino)&1) tinha precedencia errada e d[5]
       vinha sempre 00. */
    static g5_hat_filter_t hf;
    st.hat = g5_hat_filter_update(&hf, gpio);
    st.diag_pins = g5_hat_pressed_mask(gpio);
    st.diag_hat = st.hat;
    /* v7 debug: a cada ~4 s, 1 s mostrando uma pagina do log nos
       bytes d[5]/d[6] (captura HID le): D1=boots, D2=RESETREAS,
       D3=desconexoes, D4=motivo da ultima desconexao (HCI). */
    /* v8: pinos que ja foram a nivel baixo desde o boot (acumulado).
       A captura da v7 mostrou D5=0x0F D6=0x06 (so pinos 0-3 e 9/10
       baixos) e nenhum bit novo p/ L4/R4/B+/3/4; com o acumulado, uma
       captura depois de apertar cada faltante mostra o pino mesmo se
       o aperto nao coincidir com a pagina D5/D6. Linha de base sem
       apertar nada: 0x060F (pinos 0,1 USB, 2,3 analogico, 9,10
       direcional presos). Bit novo = pino do botao apertado. D9 = ultimo pino novo a ir a
       nivel baixo: apertar B+ derrubou o controle do joy.cpl na v7
       (pode ser pino de energia/reset ou curto, nao botao comum);
       se resetou, D1 boots sobe e D2 mostra o motivo; se so
       desconectou, D3/D4 registram. */
    /* v9: acumulado vive no log .noinit: se o B+ resetar o chip, a
       captura depois que voltar ainda mostra o pino envolvido. */
    {
        uint32_t novos = (~gpio) & ~m_dbg.latched_low;
        for (int i = 0; i < 32; i++)
            if (novos & (1u << i)) m_dbg.last_new_pin = (uint32_t)i;
        m_dbg.latched_low |= ~gpio;
    }
    uint32_t latched_low = m_dbg.latched_low;
    uint8_t last_new_pin = (uint8_t)m_dbg.last_new_pin;
    if (m_mode == G5_MODE_DEFAULT) { /* 0.41: debug/log stream so no padrao; PS4/Xbox nao sobrescrevem eixos */
        static uint32_t dbg_tick;
        uint32_t ph = (dbg_tick++ / 125u) % 17u; /* 1 s por fase */
        if (ph == 0u && (dbg_tick % 125u) == 1u && !m_log_streaming)
            g5_log_stream_start(); /* v10: stream apos paginas debug */
        if (m_log_streaming) {
            /* avanca ate registro valido */
            while (m_log_stream_left > 0u && m_log_stream_chunk == 0u) {
                const uint32_t *slots = (const uint32_t *)G5_LOG_FLASH_BASE;
                g5_log_rec_t r;
                m_log_stream_words[0] = slots[m_log_stream_slot*2];
                m_log_stream_words[1] = slots[m_log_stream_slot*2+1];
                m_log_stream_slot = (m_log_stream_slot + 1u) % G5_LOG_SLOTS;
                m_log_stream_left--;
                if (g5_log_decode(m_log_stream_words, &r)) break;
                if (m_log_stream_left == 0u) m_log_streaming = false;
            }
            if (m_log_streaming) {
                const uint8_t *b = (const uint8_t *)m_log_stream_words;
                uint8_t c = m_log_stream_chunk;
                st.diag_pins = (uint8_t)(0xE0u | c);
                if (c < 2u) {
                    st.diag_hat = b[c*3]; st.touch_x = b[c*3+1]; st.touch_y = b[c*3+2];
                } else {
                    st.diag_hat = b[6]; st.touch_x = b[7];
                    st.touch_y = (uint8_t)(b[0]^b[1]^b[2]^b[3]^b[4]^b[5]^b[6]^b[7]);
                }
                m_log_stream_chunk = (uint8_t)((c + 1u) % 3u);
                if (m_log_stream_chunk == 0u && m_log_stream_left == 0u)
                    m_log_streaming = false;
            }
        } else if (ph >= 4u) {
            static const uint8_t marker[13] =
                {0xD1,0xD2,0xD3,0xD4,0xD5,0xD6,0xD7,0xD8,0xD9,0xDA,0xDB,0xDC,0xDD};
            /* DA/DB (v9): bytes altos do acumulado, pinos 16-31
               (21/26/27/28 nao apareciam em D5/D6). */
            /* DC/DD v10: registros no log / ultimo seq (byte baixo) */
            uint32_t vals[13] = {m_dbg.boots, m_dbg.resetreas,
                                m_dbg.disconnects, m_dbg.last_disc_reason,
                                latched_low, latched_low >> 8,
                                hf.stuck | (g5_hat_pressed_mask(gpio) << 4),
                                (g5_hw_charge_pin() ? 1u : 0u), last_new_pin,
                                latched_low >> 16, latched_low >> 24,
                                m_log_valid_count, m_log_seq_next - 1u};
            st.diag_pins = marker[ph-4u];
            st.diag_hat = (uint8_t)vals[ph-4u];
        }
    }
    /* 0.44 INATIVIDADE_3MIN_044: 3 minutos sem atividade desliga. */
    { static uint32_t idle_hold;
      int stick_dx = (int)st.stick_x - 128;
      int stick_dy = (int)st.stick_y - 128;
      bool activity = st.buttons != 0u || st.hat != 0u ||
                      touch.pressed || touch.saturated ||
                      zone != G5_ZONE_NONE || bplus_held ||
                      m_mode_combo_active ||
                      stick_dx > G5_INACTIVITY_STICK_DEADZONE ||
                      stick_dx < -G5_INACTIVITY_STICK_DEADZONE ||
                      stick_dy > G5_INACTIVITY_STICK_DEADZONE ||
                      stick_dy < -G5_INACTIVITY_STICK_DEADZONE;
      if (activity || m_mode_pending || !m_bond_done || m_log_clearing)
          idle_hold = 0;
      else if (++idle_hold >= G5_INACTIVITY_OFF_SCANS)
          g5_hw_power_off(); }
    /* v13: varredura de LEDs removida (16/17/25 nunca acenderam
       v7-v12; dirigir pino desconhecido 90 s/boot so atrapalha o
       teste dos botoes). LED segue p/ foto/continuidade. */
    /* 0.39: saturado NAO forca relatorio a cada 8 ms (tempestade BLE era so no B+); mudanca normal envia press/release uma vez */
    if (st.buttons != 0u && (m_scan_tick % 13u) == 0u) m_have_last = false; /* 0.27: reenvia segurado */
    /* 0.41: monta o relatorio no formato do modo. Eixo direito =
       trackpad (centro sem toque), como no padrao. Gatilhos sao
       digitais no G5: analogico vai 0/255 (PS4) ou 0/1023 (Xbox). */
    uint8_t payload[16]; uint8_t payload_len;
    if (m_mode == G5_MODE_PS4) {
        static uint8_t ds4_counter;
        uint32_t b = st.buttons;
        payload_len = 9u;
        payload[0] = st.stick_x; payload[1] = st.stick_y;
        payload[2] = st.touch_x; payload[3] = st.touch_y;
        payload[4] = (uint8_t)((st.hat == 0u ? 8u : st.hat - 1u) |
            ((b & (1u<<17)) ? 0x10u : 0u) |  /* Square = X */
            ((b & (1u<<16)) ? 0x20u : 0u) |  /* Cross = A */
            ((b & (1u<<19)) ? 0x40u : 0u) |  /* Circle = B */
            ((b & (1u<<18)) ? 0x80u : 0u));  /* Triangle = Y */
        payload[5] = (uint8_t)(
            ((b & (1u<<6))  ? 0x01u : 0u) |  /* L1 */
            ((b & (1u<<7))  ? 0x02u : 0u) |  /* R1 */
            ((b & (1u<<8))  ? 0x04u : 0u) |  /* L2 */
            ((b & (1u<<9))  ? 0x08u : 0u) |  /* R2 */
            ((b & (1u<<10)) ? 0x10u : 0u) |  /* Share = select */
            ((b & (1u<<11)) ? 0x20u : 0u) |  /* Options = start */
            ((b & (1u<<13)) ? 0x40u : 0u));  /* L3 (sem R3 fisico) */
        payload[6] = (uint8_t)(((b & (1u<<12)) ? 0x01u : 0u) | /* PS = Home/mode */
                               ((ds4_counter & 0x3Fu) << 2));
        payload[7] = (b & (1u<<8)) ? 255u : 0u;  /* L2 analogico */
        payload[8] = (b & (1u<<9)) ? 255u : 0u;  /* R2 analogico */
        if (m_conn_handle != BLE_CONN_HANDLE_INVALID &&
            (!m_have_last || m_last_len != payload_len ||
             memcmp(payload, m_last_report, 6) != 0 ||
             (payload[6] & 0x03u) != (m_last_report[6] & 0x03u) ||
             memcmp(payload+7, m_last_report+7, 2) != 0))
        {
            if (ble_hids_inp_rep_send(&m_hids, 0, payload_len, payload, m_conn_handle) == NRF_SUCCESS) {
                memcpy(m_last_report, payload, payload_len);
                m_last_len = payload_len; m_have_last = true; ds4_counter++;
            }
        }
        return;
    }
    if (m_mode == G5_MODE_XBOX) {
        uint32_t b = st.buttons;
        uint16_t axes[4] = { (uint16_t)(st.stick_x * 257u), (uint16_t)(st.stick_y * 257u),
                             (uint16_t)(st.touch_x * 257u), (uint16_t)(st.touch_y * 257u) };
        payload_len = 16u;
        for (int i = 0; i < 4; i++) {
            payload[i*2] = (uint8_t)(axes[i] & 0xFFu);
            payload[i*2+1] = (uint8_t)(axes[i] >> 8);
        }
        payload[8]  = (b & (1u<<8)) ? 0xFFu : 0u; payload[9]  = (b & (1u<<8)) ? 0x03u : 0u;  /* LT 0..1023 */
        payload[10] = (b & (1u<<9)) ? 0xFFu : 0u; payload[11] = (b & (1u<<9)) ? 0x03u : 0u;  /* RT */
        payload[12] = (uint8_t)(st.hat & 0x0Fu); /* 0 neutro, 1 cima..8 */
        payload[13] = (uint8_t)(
            ((b & (1u<<16)) ? 0x01u : 0u) |  /* A */
            ((b & (1u<<19)) ? 0x02u : 0u) |  /* B */
            ((b & (1u<<17)) ? 0x08u : 0u) |  /* X */
            ((b & (1u<<18)) ? 0x10u : 0u) |  /* Y */
            ((b & (1u<<6))  ? 0x40u : 0u) |  /* LB */
            ((b & (1u<<7))  ? 0x80u : 0u));  /* RB */
        payload[14] = (uint8_t)(
            ((b & (1u<<8))  ? 0x01u : 0u) |  /* LT digital */
            ((b & (1u<<9))  ? 0x02u : 0u) |  /* RT digital */
            ((b & (1u<<10)) ? 0x04u : 0u) |  /* View = select */
            ((b & (1u<<11)) ? 0x08u : 0u) |  /* Menu = start */
            ((b & (1u<<12)) ? 0x10u : 0u) |  /* Guide = Home/mode */
            ((b & (1u<<13)) ? 0x20u : 0u));  /* L3 (sem R3 fisico) */
        payload[15] = 0u; /* Share/record: sem botao fisico dedicado */
    } else {
        uint8_t report[G5_REPORT_LEN]; g5_report_build(&st, report);
        payload_len = 11u;
        memcpy(payload, report+1, 11);
    }
    if (m_conn_handle != BLE_CONN_HANDLE_INVALID &&
        (!m_have_last || m_last_len != payload_len ||
         memcmp(payload, m_last_report, payload_len) != 0))
    {
        /* v14 BUG select/start "nao aparecem": m_last_report era
           atualizado ANTES do envio e o retorno ignorado. Com o
           stream de debug mudando o relatorio a cada 8 ms, a fila
           BLE enchia, o envio do aperto falhava e nunca era
           reenviado (last ja igual). Agora so marca como enviado
           se o envio aceitar; senao tenta de novo na proxima
           varredura (8 ms) enquanto o botao estiver apertado. */
        if (ble_hids_inp_rep_send(&m_hids, 0, payload_len, payload, m_conn_handle) == NRF_SUCCESS) {
            memcpy(m_last_report, payload, payload_len);
            m_last_len = payload_len; m_have_last = true;
        }
    }
}
static void timers_init(void)
{

    // Initialize timer module.
    uint32_t err_code = app_timer_init();
    APP_ERROR_CHECK(err_code);
    err_code = app_timer_create(&m_scan_timer_id, APP_TIMER_MODE_REPEATED, scan_timeout_handler);
    APP_ERROR_CHECK(err_code);

    // Create timers.

    /* YOUR_JOB: Create any timers to be used by the application.
                 Below is an example of how to create a timer.
                 For every new timer needed, increase the value of the macro APP_TIMER_MAX_TIMERS by
                 one.
       uint32_t err_code;
       err_code = app_timer_create(&m_app_timer_id, APP_TIMER_MODE_REPEATED, timer_timeout_handler);
       APP_ERROR_CHECK(err_code); */
}


/**@brief Function for the GAP initialization.
 *
 * @details This function sets up all the necessary GAP (Generic Access Profile) parameters of the
 *          device including the device name, appearance, and the preferred connection parameters.
 */
static void gap_params_init(void)
{
    uint32_t                err_code;
    ble_gap_conn_params_t   gap_conn_params;
    ble_gap_conn_sec_mode_t sec_mode;

    BLE_GAP_CONN_SEC_MODE_SET_OPEN(&sec_mode);

    err_code = sd_ble_gap_device_name_set(&sec_mode,
                                          (const uint8_t *)g5_mode_name(),
                                          strlen(g5_mode_name())); /* 0.41 */
    APP_ERROR_CHECK(err_code);

    err_code = sd_ble_gap_appearance_set(BLE_APPEARANCE_HID_GAMEPAD); APP_ERROR_CHECK(err_code);

    memset(&gap_conn_params, 0, sizeof(gap_conn_params));

    gap_conn_params.min_conn_interval = MIN_CONN_INTERVAL;
    gap_conn_params.max_conn_interval = MAX_CONN_INTERVAL;
    gap_conn_params.slave_latency     = SLAVE_LATENCY;
    gap_conn_params.conn_sup_timeout  = CONN_SUP_TIMEOUT;

    err_code = sd_ble_gap_ppcp_set(&gap_conn_params);
    APP_ERROR_CHECK(err_code);
}


/**@brief Function for handling Queued Write Module errors.
 *
 * @details A pointer to this function will be passed to each service which may need to inform the
 *          application about an error.
 *
 * @param[in]   nrf_error   Error code containing information about what went wrong.
 */
static void nrf_qwr_error_handler(uint32_t nrf_error)
{
    APP_ERROR_HANDLER(nrf_error);
}


/**@brief Function for handling the YYY Service events.
 * YOUR_JOB implement a service handler function depending on the event the service you are using can generate
 *
 * @details This function will be called for all YY Service events which are passed to
 *          the application.
 *
 * @param[in]   p_yy_service   YY Service structure.
 * @param[in]   p_evt          Event received from the YY Service.
 *
 *
   static void on_yys_evt(ble_yy_service_t     * p_yy_service,
                          ble_yy_service_evt_t * p_evt)
   {
    switch (p_evt->evt_type)
    {
        case BLE_YY_NAME_EVT_WRITE:
            APPL_LOG("[APPL]: charact written with value %s. ", p_evt->params.char_xx.value.p_str);
            break;

        default:
            // No implementation needed.
            break;
    }
   }*/



/* ===== Servico BLE de log v12 (pedido dele: arquivo rapido) =====
 * Servico proprio 6e400001-b5a3-f393-e0a9-e50e24dcca9e (Nordic UART
 * UUID, reutilizado como canal de log), caracteristica TX
 * 6e400003-... notify+read, RX 6e400002-... write.
 * Escrever 0x01 no RX: transmite todos os registros validos do log
 * persistente em notificacoes (registros crus de 8 bytes empacotados,
 * ate MTU-3 por notificacao), framing v13 com primeiro_seq + terminador + retransmissao 0x03.
 * Escrever 0x02: limpa o log. Nao interfere no HID. */
static uint16_t m_log_svc_handle, m_log_tx_handle, m_log_rx_handle;
static bool m_log_notify_on, m_log_ble_streaming;
static uint32_t m_log_ble_slot, m_log_ble_left;
static uint16_t m_log_mtu = 23;
static void g5_log_ble_start(void) {
    uint32_t count = m_log_valid_count;
    m_log_ble_left = count;
    m_log_ble_slot = (m_log_head_slot + G5_LOG_SLOTS - count) % G5_LOG_SLOTS;
    m_log_ble_streaming = true;
}
/* v13: retransmissao de faixa pedida pelo leitor (RX 0x03 + seq u32 +
   count u16): localiza o slot do seq e transmite count registros. */
static void g5_log_ble_start_range(uint32_t start_seq, uint32_t count) {
    const uint32_t *slots = (const uint32_t *)G5_LOG_FLASH_BASE;
    for (uint32_t i = 0; i < G5_LOG_SLOTS; i++) {
        g5_log_rec_t r;
        uint32_t w[2] = {slots[i*2], slots[i*2+1]};
        if (g5_log_decode(w, &r) && r.seq == start_seq) {
            m_log_ble_slot = i;
            m_log_ble_left = count;
            m_log_ble_streaming = true;
            return;
        }
    }
    m_log_ble_left = 0; m_log_ble_streaming = true; /* so terminador */
}
/* v13 framing: cada notificacao = u32 primeiro_seq + N registros de
   8 B (N>=1); terminador = 0xFFFFFFFF + u32 total_validos + u32
   ultimo_seq. BUG v12: o pump avancava slot/left ao montar o buffer
   e, se sd_ble_gatts_hvx falhasse (fila cheia), descartava o buffer
   inteiro (30 registros: seq 31-60 sumiram na etapa 16). Agora so
   avanca depois do hvx aceitar; falha = tenta de novo no proximo
   HVN_TX_COMPLETE/scan, sem perder nem desalinhar. */
static void g5_log_ble_pump(void) {
    if (!m_log_ble_streaming || !m_log_notify_on ||
        m_conn_handle == BLE_CONN_HANDLE_INVALID) return;
    uint8_t buf[244]; uint16_t cap = m_log_mtu > 3u ? m_log_mtu - 3u : 20u;
    if (cap > sizeof(buf)) cap = sizeof(buf);
    while (true) {
        uint32_t slot = m_log_ble_slot, left = m_log_ble_left;
        uint16_t len = 4u; /* cabecalho primeiro_seq */
        uint32_t first_seq = 0xFFFFFFFFu;
        while (left > 0u && len + 8u <= cap) {
            const uint32_t *slots = (const uint32_t *)G5_LOG_FLASH_BASE;
            g5_log_rec_t r;
            uint32_t w[2] = {slots[slot*2], slots[slot*2+1]};
            slot = (slot + 1u) % G5_LOG_SLOTS;
            left--;
            if (!g5_log_decode(w, &r)) continue;
            if (first_seq == 0xFFFFFFFFu) first_seq = r.seq;
            memcpy(buf + len, w, 8); len = (uint16_t)(len + 8u);
        }
        bool last = (left == 0u);
        if (len == 4u) {
            /* nada valido restante: terminador */
            uint32_t term[3] = {0xFFFFFFFFu, m_log_valid_count,
                                m_log_seq_next - 1u};
            memcpy(buf, term, 12); len = 12u;
        } else {
            memcpy(buf, &first_seq, 4);
        }
        ble_gatts_hvx_params_t hvx; memset(&hvx, 0, sizeof(hvx));
        hvx.handle = m_log_tx_handle; hvx.type = BLE_GATT_HVX_NOTIFICATION;
        hvx.p_len = &len; hvx.p_data = buf;
        if (sd_ble_gatts_hvx(m_conn_handle, &hvx) != NRF_SUCCESS)
            return; /* nao avancou: mesmo buffer na proxima chamada */
        m_log_ble_slot = slot; m_log_ble_left = left;
        if (len == 12u && first_seq == 0xFFFFFFFFu) {
            m_log_ble_streaming = false; return;
        }
        if (last) continue; /* proxima volta manda o terminador */
    }
}
static void g5_log_service_init(void) {
    ble_uuid128_t base = {{0x9e,0xca,0xdc,0x24,0x0e,0xe5,0xa9,0xe0,
                           0x93,0xf3,0xa3,0xb5,0x01,0x00,0x40,0x6e}};
    uint8_t uuid_type;
    APP_ERROR_CHECK(sd_ble_uuid_vs_add(&base, &uuid_type));
    ble_uuid_t svc_uuid = {0x0001, uuid_type};
    APP_ERROR_CHECK(sd_ble_gatts_service_add(BLE_GATTS_SRVC_TYPE_PRIMARY,
                                            &svc_uuid, &m_log_svc_handle));
    ble_gatts_char_md_t cmd; ble_gatts_attr_md_t amd; ble_gatts_attr_t attr;
    ble_uuid_t tx_uuid = {0x0003, uuid_type};
    memset(&cmd,0,sizeof(cmd)); cmd.char_props.notify = 1; cmd.char_props.read = 1;
    memset(&amd,0,sizeof(amd)); BLE_GAP_CONN_SEC_MODE_SET_OPEN(&amd.read_perm);
    BLE_GAP_CONN_SEC_MODE_SET_OPEN(&amd.write_perm); amd.vloc = BLE_GATTS_VLOC_STACK;
    memset(&attr,0,sizeof(attr)); attr.p_uuid = &tx_uuid; attr.p_attr_md = &amd;
    attr.max_len = 244; attr.init_len = 0;
    ble_gatts_char_handles_t h;
    APP_ERROR_CHECK(sd_ble_gatts_characteristic_add(m_log_svc_handle, &cmd, &attr, &h));
    m_log_tx_handle = h.value_handle;
    ble_uuid_t rx_uuid = {0x0002, uuid_type};
    memset(&cmd,0,sizeof(cmd)); cmd.char_props.write = 1; cmd.char_props.write_wo_resp = 1;
    memset(&attr,0,sizeof(attr)); attr.p_uuid = &rx_uuid; attr.p_attr_md = &amd;
    attr.max_len = 20; attr.init_len = 0;
    APP_ERROR_CHECK(sd_ble_gatts_characteristic_add(m_log_svc_handle, &cmd, &attr, &h));
    m_log_rx_handle = h.value_handle;
}
/**@brief Function for initializing services that will be used by the application.
 */
static void services_init(void)
{
    uint32_t                  err_code;
    nrf_ble_qwr_init_t        qwr_init  = {0};
    ble_dfu_buttonless_init_t dfus_init = {0};

    // Initialize Queued Write Module.
    qwr_init.error_handler = nrf_qwr_error_handler;

    err_code = nrf_ble_qwr_init(&m_qwr, &qwr_init);
    APP_ERROR_CHECK(err_code);

    dfus_init.evt_handler = ble_dfu_evt_handler;

    err_code = ble_dfu_buttonless_init(&dfus_init);
    APP_ERROR_CHECK(err_code);
    g5_log_service_init(); /* v12 log rapido via BLE */


    /* G5: DIS + BAS + HIDS (gamepad, report ID 2, 11 bytes de dados:
       X,Y,Z,Rz, pad16, botoes32, hat4+pad4 = formato coletado sem o ID) */
    {
        ble_dis_init_t dis_init; memset(&dis_init,0,sizeof(dis_init));
        /* 0.41: identidade por modo (nome ja vai no GAP). */
        const char *manuf = (m_mode == G5_MODE_PS4) ? "Sony Computer Entertainment" :
                            (m_mode == G5_MODE_XBOX) ? "Microsoft" : MANUFACTURER_NAME;
        const char *model = (m_mode == G5_MODE_PS4) ? "Wireless Controller" :
                            (m_mode == G5_MODE_XBOX) ? "Xbox Wireless Controller" : "G5";
        ble_srv_ascii_to_utf8(&dis_init.manufact_name_str, (char*)manuf);
        ble_srv_ascii_to_utf8(&dis_init.model_num_str, (char*)model);
        ble_srv_ascii_to_utf8(&dis_init.fw_rev_str, (char*)"0.47");
        /* PnP ID por modo: padrao 05AC/057A (sem ele o Windows nao
           cria o HID filho), PS4 054C/09CC, Xbox 045E/0B13. */
        static ble_dis_pnp_id_t pnp_id;
        pnp_id.vendor_id_source = 2;
        pnp_id.vendor_id = (m_mode == G5_MODE_PS4) ? 0x054C :
                           (m_mode == G5_MODE_XBOX) ? 0x045E : 0x05AC;
        pnp_id.product_id = (m_mode == G5_MODE_PS4) ? 0x09CC :
                            (m_mode == G5_MODE_XBOX) ? 0x0B13 : 0x057A;
        pnp_id.product_version = 0x0100;
        dis_init.p_pnp_id = &pnp_id;
        dis_init.dis_char_rd_sec = SEC_OPEN;
        err_code = ble_dis_init(&dis_init); APP_ERROR_CHECK(err_code);
        ble_bas_init_t bas_init; memset(&bas_init,0,sizeof(bas_init));
        bas_init.evt_handler = NULL; bas_init.support_notification = true;
        bas_init.p_report_ref = NULL; bas_init.initial_batt_level = m_batt_valid ? m_batt_percent : 100; /* 0.43: nasce com a leitura real */
        bas_init.bl_rd_sec = SEC_OPEN; bas_init.bl_cccd_wr_sec = SEC_OPEN;
        bas_init.bl_report_rd_sec = SEC_OPEN;
        err_code = ble_bas_init(&m_bas, &bas_init); APP_ERROR_CHECK(err_code);
        /* Report map padrao (coletado, ID 2, 11 bytes). */
        static const uint8_t report_map_default[] = {
          0x05,0x01, 0x09,0x05, 0xA1,0x01, 0x85,0x02,
          0x09,0x30, 0x09,0x31, 0x09,0x32, 0x09,0x35,
          0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08, 0x95,0x04, 0x81,0x02,
          0x75,0x10, 0x95,0x01, 0x81,0x03,
          0x05,0x09, 0x19,0x01, 0x29,0x20, 0x15,0x00, 0x25,0x01,
          0x75,0x01, 0x95,0x20, 0x81,0x02,
          0x05,0x01, 0x09,0x39, 0x15,0x01, 0x25,0x08, 0x35,0x00,
          0x46,0x3B,0x01, 0x65,0x14, 0x75,0x04, 0x95,0x01, 0x81,0x42,
          0x75,0x04, 0x95,0x01, 0x81,0x03, 0xC0 };
        /* 0.41 PS4: descritor do relatorio simples do DualShock 4
           (ID 1, 9 bytes: LX LY RX RY, hat+botoes, botoes, PS+
           contador, L2, R2). O DS4 original e Bluetooth classico;
           aqui e BLE/HoG com identidade e formato compativeis, sem
           rumble/lightbar/gyro (sem motor no G5). */
        static const uint8_t report_map_ps4[] = {
          0x05,0x01, 0x09,0x05, 0xA1,0x01, 0x85,0x01,
          0x09,0x30, 0x09,0x31, 0x09,0x33, 0x09,0x34,
          0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08, 0x95,0x04, 0x81,0x02,
          0x09,0x39, 0x15,0x00, 0x25,0x07, 0x35,0x00, 0x46,0x3B,0x01,
          0x65,0x14, 0x75,0x04, 0x95,0x01, 0x81,0x42, 0x65,0x00, 0x45,0x00,
          0x05,0x09, 0x19,0x01, 0x29,0x0E, 0x15,0x00, 0x25,0x01,
          0x75,0x01, 0x95,0x0E, 0x81,0x02,
          0x06,0x00,0xFF, 0x09,0x20, 0x75,0x06, 0x95,0x01,
          0x15,0x00, 0x25,0x3F, 0x81,0x02,
          0x05,0x01, 0x09,0x32, 0x09,0x35, 0x15,0x00, 0x26,0xFF,0x00,
          0x75,0x08, 0x95,0x02, 0x81,0x02, 0xC0 };
        /* 0.41 Xbox: descritor BLE do Xbox Wireless Controller
           (ID 1, 16 bytes; saida ID 3 de rumble aceita e ignorada,
           sem motor no G5). */
        static const uint8_t report_map_xbox[] = {
          0x05,0x01, 0x09,0x05, 0xA1,0x01, 0x85,0x01,
          0x09,0x01, 0xA1,0x00, 0x09,0x30, 0x09,0x31, 0x15,0x00,
          0x27,0xFF,0xFF,0x00,0x00, 0x95,0x02, 0x75,0x10, 0x81,0x02, 0xC0,
          0x09,0x01, 0xA1,0x00, 0x09,0x32, 0x09,0x35, 0x15,0x00,
          0x27,0xFF,0xFF,0x00,0x00, 0x95,0x02, 0x75,0x10, 0x81,0x02, 0xC0,
          0x05,0x02, 0x0A,0xC5,0x00, 0x15,0x00, 0x26,0xFF,0x03,
          0x95,0x01, 0x75,0x0A, 0x81,0x02, 0x15,0x00, 0x25,0x00,
          0x75,0x06, 0x95,0x01, 0x81,0x03,
          0x05,0x02, 0x0A,0xC4,0x00, 0x15,0x00, 0x26,0xFF,0x03,
          0x95,0x01, 0x75,0x0A, 0x81,0x02, 0x15,0x00, 0x25,0x00,
          0x75,0x06, 0x95,0x01, 0x81,0x03,
          0x05,0x01, 0x09,0x39, 0x15,0x01, 0x25,0x08, 0x35,0x00,
          0x46,0x3B,0x01, 0x65,0x14, 0x75,0x04, 0x95,0x01, 0x81,0x42,
          0x15,0x00, 0x25,0x00, 0x35,0x00, 0x45,0x00, 0x65,0x00,
          0x75,0x04, 0x95,0x01, 0x81,0x03,
          0x05,0x09, 0x19,0x01, 0x29,0x0F, 0x15,0x00, 0x25,0x01,
          0x75,0x01, 0x95,0x0F, 0x81,0x02, 0x15,0x00, 0x25,0x00,
          0x75,0x01, 0x95,0x01, 0x81,0x03,
          0x05,0x0C, 0x0A,0xB2,0x00, 0x15,0x00, 0x25,0x01, 0x95,0x01,
          0x75,0x01, 0x81,0x02, 0x15,0x00, 0x25,0x00, 0x75,0x07,
          0x95,0x01, 0x81,0x03,
          0x05,0x0F, 0x09,0x21, 0x85,0x03, 0xA1,0x02, 0x0A,0x97,0x00,
          0x15,0x00, 0x25,0x01, 0x75,0x04, 0x95,0x01, 0x91,0x02,
          0x15,0x00, 0x25,0x00, 0x75,0x04, 0x95,0x01, 0x91,0x03,
          0x09,0x70, 0x15,0x00, 0x25,0x64, 0x75,0x08, 0x95,0x04, 0x91,0x02,
          0x09,0x50, 0x66,0x01,0x10, 0x55,0x0E, 0x15,0x00, 0x26,0xFF,0x00,
          0x75,0x08, 0x95,0x01, 0x91,0x02,
          0x0A,0xA7,0x00, 0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08,
          0x95,0x01, 0x91,0x02, 0x65,0x00, 0x55,0x00,
          0x09,0x7C, 0x15,0x00, 0x26,0xFF,0x00, 0x75,0x08, 0x95,0x01,
          0x91,0x02, 0xC0, 0xC0 };
        uint8_t *report_map = (uint8_t *)( (m_mode == G5_MODE_PS4) ? report_map_ps4 :
                              (m_mode == G5_MODE_XBOX) ? report_map_xbox : report_map_default);
        uint16_t report_map_len = (m_mode == G5_MODE_PS4) ? (uint16_t)sizeof(report_map_ps4) :
                                  (m_mode == G5_MODE_XBOX) ? (uint16_t)sizeof(report_map_xbox) :
                                  (uint16_t)sizeof(report_map_default);
        ble_hids_init_t hids_init; memset(&hids_init,0,sizeof(hids_init));
        hids_init.evt_handler = NULL;
        hids_init.is_kb = false; hids_init.is_mouse = false;
        static ble_hids_inp_rep_init_t inp_rep[1]; memset(inp_rep,0,sizeof(inp_rep));
        inp_rep[0].max_len = (m_mode == G5_MODE_PS4) ? 9u :
                             (m_mode == G5_MODE_XBOX) ? 16u : 11u;
        inp_rep[0].rep_ref.report_id = (m_mode == G5_MODE_DEFAULT) ? 2u : 1u;
        inp_rep[0].rep_ref.report_type = BLE_HIDS_REP_TYPE_INPUT;
        inp_rep[0].sec.cccd_wr = SEC_JUST_WORKS;
        inp_rep[0].sec.rd = SEC_JUST_WORKS;
        static ble_hids_outp_rep_init_t outp_rep[1]; memset(outp_rep,0,sizeof(outp_rep));
        outp_rep[0].max_len = 8u;
        outp_rep[0].rep_ref.report_id = 3u;
        outp_rep[0].rep_ref.report_type = BLE_HIDS_REP_TYPE_OUTPUT;
        outp_rep[0].sec.rd = SEC_JUST_WORKS;
        outp_rep[0].sec.wr = SEC_JUST_WORKS;
        hids_init.outp_rep_count = (m_mode == G5_MODE_XBOX) ? 1u : 0u;
        hids_init.p_outp_rep_array = outp_rep;
        hids_init.inp_rep_count = 1;
        hids_init.p_inp_rep_array = inp_rep;
        hids_init.rep_map.data_len = report_map_len;
        hids_init.rep_map.p_data = report_map;
        hids_init.hid_information.bcd_hid = 0x0101;
        hids_init.hid_information.b_country_code = 0;
        hids_init.hid_information.flags = HID_INFO_FLAG_REMOTE_WAKE_MSK | HID_INFO_FLAG_NORMALLY_CONNECTABLE_MSK;
        hids_init.included_services_count = 0;
        hids_init.rep_map.rd_sec = SEC_JUST_WORKS;
        hids_init.hid_information.rd_sec = SEC_JUST_WORKS;
        hids_init.boot_kb_inp_rep_sec.cccd_wr = SEC_JUST_WORKS;
        hids_init.boot_kb_inp_rep_sec.rd = SEC_JUST_WORKS;
        hids_init.boot_kb_outp_rep_sec.rd = SEC_JUST_WORKS;
        hids_init.boot_kb_outp_rep_sec.wr = SEC_JUST_WORKS;
        hids_init.boot_mouse_inp_rep_sec.cccd_wr = SEC_JUST_WORKS;
        hids_init.boot_mouse_inp_rep_sec.rd = SEC_JUST_WORKS;
        hids_init.protocol_mode_rd_sec = SEC_JUST_WORKS;
        hids_init.protocol_mode_wr_sec = SEC_JUST_WORKS;
        hids_init.ctrl_point_wr_sec = SEC_JUST_WORKS;
        err_code = ble_hids_init(&m_hids, &hids_init); APP_ERROR_CHECK(err_code);
    }
    /* YOUR_JOB: Add code to initialize the services used by the application.
       uint32_t                           err_code;
       ble_xxs_init_t                     xxs_init;
       ble_yys_init_t                     yys_init;

       // Initialize XXX Service.
       memset(&xxs_init, 0, sizeof(xxs_init));

       xxs_init.evt_handler                = NULL;
       xxs_init.is_xxx_notify_supported    = true;
       xxs_init.ble_xx_initial_value.level = 100;

       err_code = ble_bas_init(&m_xxs, &xxs_init);
       APP_ERROR_CHECK(err_code);

       // Initialize YYY Service.
       memset(&yys_init, 0, sizeof(yys_init));
       yys_init.evt_handler                  = on_yys_evt;
       yys_init.ble_yy_initial_value.counter = 0;

       err_code = ble_yy_service_init(&yys_init, &yy_init);
       APP_ERROR_CHECK(err_code);
     */
}


/**@brief Function for handling the Connection Parameters Module.
 *
 * @details This function will be called for all events in the Connection Parameters Module which
 *          are passed to the application.
 *          @note All this function does is to disconnect. This could have been done by simply
 *                setting the disconnect_on_fail config parameter, but instead we use the event
 *                handler mechanism to demonstrate its use.
 *
 * @param[in] p_evt  Event received from the Connection Parameters Module.
 */
static void on_conn_params_evt(ble_conn_params_evt_t * p_evt)
{
    uint32_t err_code;

    if (p_evt->evt_type == BLE_CONN_PARAMS_EVT_FAILED)
    {
        err_code = sd_ble_gap_disconnect(m_conn_handle, BLE_HCI_CONN_INTERVAL_UNACCEPTABLE);
        APP_ERROR_CHECK(err_code);
    }
}


/**@brief Function for handling a Connection Parameters error.
 *
 * @param[in] nrf_error  Error code containing information about what went wrong.
 */
static void conn_params_error_handler(uint32_t nrf_error)
{
    APP_ERROR_HANDLER(nrf_error);
}


/**@brief Function for initializing the Connection Parameters module.
 */
static void conn_params_init(void)
{
    uint32_t               err_code;
    ble_conn_params_init_t cp_init;

    memset(&cp_init, 0, sizeof(cp_init));

    cp_init.p_conn_params                  = NULL;
    cp_init.first_conn_params_update_delay = FIRST_CONN_PARAMS_UPDATE_DELAY;
    cp_init.next_conn_params_update_delay  = NEXT_CONN_PARAMS_UPDATE_DELAY;
    cp_init.max_conn_params_update_count   = MAX_CONN_PARAMS_UPDATE_COUNT;
    cp_init.start_on_notify_cccd_handle    = BLE_GATT_HANDLE_INVALID;
    cp_init.disconnect_on_fail             = false;
    cp_init.evt_handler                    = on_conn_params_evt;
    cp_init.error_handler                  = conn_params_error_handler;

    err_code = ble_conn_params_init(&cp_init);
    APP_ERROR_CHECK(err_code);
}


/**@brief Function for starting timers.
 */
static void application_timers_start(void)
{
    ret_code_t err_code = app_timer_start(m_scan_timer_id, APP_TIMER_TICKS(8), NULL);
    APP_ERROR_CHECK(err_code);
    /* YOUR_JOB: Start your timers. below is an example of how to start a timer.
       uint32_t err_code;
       err_code = app_timer_start(m_app_timer_id, TIMER_INTERVAL, NULL);
       APP_ERROR_CHECK(err_code); */
}


/**@brief Function for putting the chip into sleep mode.
 *
 * @note This function will not return.
 */
static void sleep_mode_enter(void)
{
    uint32_t err_code;
    /* sem BSP: LED do kit usa pinos do G5 */

    // Prepare wakeup buttons.
    err_code = bsp_btn_ble_sleep_mode_prepare();
    APP_ERROR_CHECK(err_code);

    //Disable SoftDevice. It is required to be able to write to GPREGRET2 register (SoftDevice API blocks it).
    //GPREGRET2 register holds the information about skipping CRC check on next boot.
    err_code = nrf_sdh_disable_request();
    APP_ERROR_CHECK(err_code);
}


/**@brief Function for handling advertising events.
 *
 * @details This function will be called for advertising events which are passed to the application.
 *
 * @param[in] ble_adv_evt  Advertising event.
 */
static void on_adv_evt(ble_adv_evt_t ble_adv_evt)
{

    switch (ble_adv_evt)
    {
        case BLE_ADV_EVT_FAST:
            /* sem BSP: LED do kit usa pinos do G5 */
            break;

        case BLE_ADV_EVT_IDLE:
            sleep_mode_enter();
            break;

        default:
            break;
    }
}


/**@brief Function for handling BLE events.
 *
 * @param[in]   p_ble_evt   Bluetooth stack event.
 * @param[in]   p_context   Unused.
 */
static void ble_evt_handler(ble_evt_t const * p_ble_evt, void * p_context)
{
    uint32_t err_code = NRF_SUCCESS;

    switch (p_ble_evt->header.evt_id)
    {
        case BLE_GAP_EVT_DISCONNECTED:
            /* v7: limpar o handle (antes ficava velho e o controle
               podia sumir do Windows) e registrar no log de debug. */
            m_dbg.disconnects++;
            m_dbg.last_disc_reason =
                p_ble_evt->evt.gap_evt.params.disconnected.reason;
            g5_log_queue_rec(7u, (uint8_t)(m_dbg.last_disc_reason & 0x1Fu));
            m_log_notify_on = false; m_log_ble_streaming = false;
            m_conn_handle = BLE_CONN_HANDLE_INVALID;
            m_ble_connected = false; /* 0.40: desconectou, LED volta a piscar */
            break;

        case BLE_GAP_EVT_CONNECTED:
            /* sem BSP: LED do kit usa pinos do G5 */
            m_dbg.connects++;
            g5_log_queue_rec(6u, 0u);
            m_conn_handle = p_ble_evt->evt.gap_evt.conn_handle;
            m_ble_connected = true; /* 0.40 */
            if (m_batt_valid) /* 0.45: BAS real ao conectar */
                (void)ble_bas_battery_level_update(&m_bas, m_batt_percent, m_conn_handle);
            err_code = nrf_ble_qwr_conn_handle_assign(&m_qwr, m_conn_handle);
            APP_ERROR_CHECK(err_code);
            break;

        case BLE_GATTS_EVT_WRITE: {
            const ble_gatts_evt_write_t *w = &p_ble_evt->evt.gatts_evt.params.write;
            if (w->handle == m_log_tx_handle + 1u && w->len >= 2u)
                m_log_notify_on = (w->data[0] & 0x01u) != 0u;
            if (w->handle == m_log_rx_handle && w->len >= 1u) {
                if (w->data[0] == 0x01u) { g5_log_ble_start(); g5_log_ble_pump(); }
                else if (w->data[0] == 0x03u && w->len >= 7u) {
                    uint32_t sq = (uint32_t)w->data[1] | ((uint32_t)w->data[2] << 8) |
                                  ((uint32_t)w->data[3] << 16) | ((uint32_t)w->data[4] << 24);
                    uint32_t ct = (uint32_t)w->data[5] | ((uint32_t)w->data[6] << 8);
                    g5_log_ble_start_range(sq, ct); g5_log_ble_pump();
                }
                else if (w->data[0] == 0x02u && !m_log_clearing && !m_log_busy) {
                    m_log_clearing = true; m_log_clear_page = 0;
                    m_log_q_head = m_log_q_tail = 0;
                }
            }
            break;
        }
        case BLE_GATTS_EVT_HVN_TX_COMPLETE:
            g5_log_ble_pump();
            break;
        case BLE_GATTS_EVT_EXCHANGE_MTU_REQUEST:
            m_log_mtu = p_ble_evt->evt.gatts_evt.params.exchange_mtu_request.client_rx_mtu;
            if (m_log_mtu > 247u) m_log_mtu = 247u;
            (void)sd_ble_gatts_exchange_mtu_reply(p_ble_evt->evt.gap_evt.conn_handle, m_log_mtu);
            break;
        case BLE_GAP_EVT_PHY_UPDATE_REQUEST:
        {
            NRF_LOG_DEBUG("PHY update request.");
            ble_gap_phys_t const phys =
            {
                .rx_phys = BLE_GAP_PHY_AUTO,
                .tx_phys = BLE_GAP_PHY_AUTO,
            };
            err_code = sd_ble_gap_phy_update(p_ble_evt->evt.gap_evt.conn_handle, &phys);
            APP_ERROR_CHECK(err_code);
            break;
        }

        case BLE_GATTC_EVT_TIMEOUT:
            // Disconnect on GATT Client timeout event.
            NRF_LOG_DEBUG("GATT Client Timeout.");
            err_code = sd_ble_gap_disconnect(p_ble_evt->evt.gattc_evt.conn_handle,
                                             BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
            APP_ERROR_CHECK(err_code);
            break;

        case BLE_GATTS_EVT_TIMEOUT:
            // Disconnect on GATT Server timeout event.
            NRF_LOG_DEBUG("GATT Server Timeout.");
            err_code = sd_ble_gap_disconnect(p_ble_evt->evt.gatts_evt.conn_handle,
                                             BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
            APP_ERROR_CHECK(err_code);
            break;

        default:
            // No implementation needed.
            break;
    }
}


/**@brief Function for initializing the BLE stack.
 *
 * @details Initializes the SoftDevice and the BLE event interrupt.
 */
static void ble_stack_init(void)
{
    ret_code_t err_code;

    err_code = nrf_sdh_enable_request();
    APP_ERROR_CHECK(err_code);

    // Configure the BLE stack using the default settings.
    // Fetch the start address of the application RAM.
    uint32_t ram_start = 0;
    err_code = nrf_sdh_ble_default_cfg_set(APP_BLE_CONN_CFG_TAG, &ram_start);
    APP_ERROR_CHECK(err_code);

    // Enable BLE stack.
    err_code = nrf_sdh_ble_enable(&ram_start);
    APP_ERROR_CHECK(err_code);

    NRF_SDH_BLE_OBSERVER(m_ble_observer, APP_BLE_OBSERVER_PRIO, ble_evt_handler, NULL);
    /* 0.42: guarda o endereco de fabrica; quem aplica o endereco
       do modo e g5_mode_identity_apply(), depois do pm_init(),
       pelo Peer Manager e conferindo o resultado. */
    m_factory_addr_valid =
        (sd_ble_gap_addr_get(&m_factory_addr) == NRF_SUCCESS);
}


/**@brief Function for the Peer Manager initialization.
 */
static void peer_manager_init()
{
    ble_gap_sec_params_t sec_param;
    ret_code_t           err_code;

    err_code = pm_init();
    APP_ERROR_CHECK(err_code);

    memset(&sec_param, 0, sizeof(ble_gap_sec_params_t));

    // Security parameters to be used for all security procedures.
    sec_param.bond           = SEC_PARAM_BOND;
    sec_param.mitm           = SEC_PARAM_MITM;
    sec_param.lesc           = SEC_PARAM_LESC;
    sec_param.keypress       = SEC_PARAM_KEYPRESS;
    sec_param.io_caps        = SEC_PARAM_IO_CAPABILITIES;
    sec_param.oob            = SEC_PARAM_OOB;
    sec_param.min_key_size   = SEC_PARAM_MIN_KEY_SIZE;
    sec_param.max_key_size   = SEC_PARAM_MAX_KEY_SIZE;
    sec_param.kdist_own.enc  = 1;
    sec_param.kdist_own.id   = 1;
    sec_param.kdist_peer.enc = 1;
    sec_param.kdist_peer.id  = 1;

    err_code = pm_sec_params_set(&sec_param);
    APP_ERROR_CHECK(err_code);

    err_code = pm_register(pm_evt_handler);
    APP_ERROR_CHECK(err_code);

    g5_mode_identity_apply();    /* 0.42: MAC/IRK distintos por modo */
    g5_bond_reconcile_start();   /* 0.42: bonds separados por modo */
}


/** @brief Clear bonding information from persistent storage.
 */
static void delete_bonds(void)
{
    ret_code_t err_code;

    NRF_LOG_INFO("Erase bonds!");

    err_code = pm_peers_delete();
    APP_ERROR_CHECK(err_code);
}


/**@brief Function for handling events from the BSP module.
 *
 * @param[in]   event   Event generated when button is pressed.
 */
static void bsp_event_handler(bsp_event_t event) __attribute__((unused));
static void bsp_event_handler(bsp_event_t event)
{
    uint32_t err_code;

    switch (event)
    {
        case BSP_EVENT_SLEEP:
            sleep_mode_enter();
            break; // BSP_EVENT_SLEEP

        case BSP_EVENT_DISCONNECT:
            err_code = sd_ble_gap_disconnect(m_conn_handle,
                                             BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
            if (err_code != NRF_ERROR_INVALID_STATE)
            {
                APP_ERROR_CHECK(err_code);
            }
            break; // BSP_EVENT_DISCONNECT

        case BSP_EVENT_WHITELIST_OFF:
            if (m_conn_handle == BLE_CONN_HANDLE_INVALID)
            {
                err_code = ble_advertising_restart_without_whitelist(&m_advertising);
                if (err_code != NRF_ERROR_INVALID_STATE)
                {
                    APP_ERROR_CHECK(err_code);
                }
            }
            break; // BSP_EVENT_KEY_0

        default:
            break;
    }
}


/**@brief Function for initializing the Advertising functionality.
 */
static void advertising_init(void)
{
    uint32_t               err_code;
    ble_advertising_init_t init;

    memset(&init, 0, sizeof(init));

    init.advdata.name_type               = BLE_ADVDATA_FULL_NAME;
    init.advdata.include_appearance      = true;
    init.advdata.flags                   = BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE;
    init.advdata.uuids_complete.uuid_cnt = sizeof(m_adv_uuids) / sizeof(m_adv_uuids[0]);
    init.advdata.uuids_complete.p_uuids  = m_adv_uuids;

    advertising_config_get(&init.config);

    init.evt_handler = on_adv_evt;

    err_code = ble_advertising_init(&m_advertising, &init);
    APP_ERROR_CHECK(err_code);

    ble_advertising_conn_cfg_tag_set(&m_advertising, APP_BLE_CONN_CFG_TAG);
}


/**@brief Function for initializing buttons and leds.
 *
 * @param[out] p_erase_bonds  Will be true if the clear bonding button was pressed to wake the application up.
 */
static void buttons_leds_init(bool * p_erase_bonds)
{
    *p_erase_bonds = false; /* sem BSP: pinos sao botoes do G5 */
}


/**@brief Function for the Power manager.
 */
static void log_init(void)
{
    uint32_t err_code = NRF_LOG_INIT(NULL);
    APP_ERROR_CHECK(err_code);

    NRF_LOG_DEFAULT_BACKENDS_INIT();
}


/**@brief   Function for initializing the GATT module.
 * @details The GATT module handles ATT_MTU and Data Length update procedures automatically.
 */
static void gatt_init(void)
{
    ret_code_t err_code = nrf_ble_gatt_init(&m_gatt, NULL);
    APP_ERROR_CHECK(err_code);
}


/**@brief Function for starting advertising.
 */
static void advertising_start(bool erase_bonds)
{
    if (erase_bonds == true)
    {
        delete_bonds();
        // Advertising is started by PM_EVT_PEERS_DELETE_SUCCEEDED event.
    }
    else
    {
        uint32_t err_code = ble_advertising_start(&m_advertising, BLE_ADV_MODE_FAST);
        APP_ERROR_CHECK(err_code);

        NRF_LOG_DEBUG("advertising is started");
    }
}

static void power_management_init(void)
{
    uint32_t err_code = nrf_pwr_mgmt_init();
    APP_ERROR_CHECK(err_code);
}


/**@brief Function for handling the idle state (main loop).
 *
 * @details If there is no pending log operation, then sleep until next the next event occurs.
 */
static void idle_state_handle(void)
{
    if (NRF_LOG_PROCESS() == false)
    {
        nrf_pwr_mgmt_run();
    }
}


/**@brief Function for application main entry.
 */
int main(void)
{
    bool       erase_bonds;
    ret_code_t err_code;

    /* power_hold_early: P0.30 alto antes de qualquer init (trava de energia) */
    *(volatile uint32_t *)0x50000508u = (1u << 30);
    *(volatile uint32_t *)(0x50000700u + 4u*30u) = 3u | (3u<<2) | (3u<<8); /* 0.39 B+: trava forte H0H1+pull-up desde a primeira instrucao */
    g5_hw_boot_gate(); /* 0.47: toque longo no Home p/ ligar; plugado desligado so carrega */
    /* v13 CAUSA do direcional baixo/esquerda mortos: P0.09/P0.10 sao
       os pinos NFC do nRF52832. UICR NFCPINS (0x1000120C) bit0:
       0=GPIO, 1=NFC (nrf52_bitfields.h). Flash apagada = 0xFFFFFFFF
       = NFC ligado. O ERASEALL da instalacao apagou o UICR de
       fabrica (que tinha NFCPINS=...FE) e so reescrevemos
       bootloader/MBR: desde entao 9/10 sao antena NFC, leem nivel
       baixo fixo e nao respondem ao botao. Correcao: limpar o bit0
       (escrita em flash so apaga bits, nao precisa erase) e resetar
       p/ valer. Se a escrita nao pegar, nao reseta (sem loop). */
    if ((*(volatile uint32_t *)0x1000120Cu & 1u) != 0u) {
        volatile uint32_t *nvmc_ready  = (volatile uint32_t *)0x4001E400u;
        volatile uint32_t *nvmc_config = (volatile uint32_t *)0x4001E504u;
        while (*nvmc_ready == 0u) { }
        *nvmc_config = 1u; /* WEN: escrita habilitada */
        while (*nvmc_ready == 0u) { }
        *(volatile uint32_t *)0x1000120Cu = 0xFFFFFFFEu;
        while (*nvmc_ready == 0u) { }
        *nvmc_config = 0u; /* REN */
        while (*nvmc_ready == 0u) { }
        if ((*(volatile uint32_t *)0x1000120Cu & 1u) == 0u) {
            /* reset p/ NFCPINS valer (SCB AIRCR, sem SoftDevice ainda) */
            *(volatile uint32_t *)0xE000ED0Cu = 0x05FA0004u;
            for (;;) { }
        }
    }
    log_init();

    // Initialize the async SVCI interface to bootloader before any interrupts are enabled.
    err_code = ble_dfu_buttonless_async_svci_init();
    APP_ERROR_CHECK(err_code);

    g5_mode_load(); /* 0.41: modo persistido antes de GAP/servicos */
    g5_debug_init();
    g5_hw_init(); g5_zones_init_default(&m_zones);
    g5_battery_sample(false, false); /* 0.43: 1a leitura antes do BAS */
    timers_init();
    power_management_init();
    buttons_leds_init(&erase_bonds);
    ble_stack_init();
    g5_log_init(); /* v10: apos SD (fstorage backend SD) */
    m_mode_fs_ready = (nrf_fstorage_init(&m_mode_fs, &nrf_fstorage_sd, NULL) == NRF_SUCCESS); /* 0.41 */
    g5_hw_uart_rx_init(); /* v22: UART RX P0.16 115200 so escuta, apos SD */
    peer_manager_init();
    gap_params_init();
    gatt_init();
    advertising_init();
    services_init();
    conn_params_init();

    NRF_LOG_INFO("Buttonless DFU Application started.");

    // Start execution.
    application_timers_start();
    (void)erase_bonds;
    m_adv_ready = true;          /* 0.42: anuncia apos reconciliar bonds */
    g5_bond_maybe_start_adv();

    // Enter main loop.
    for (;;)
    {
        idle_state_handle();
    }
}

/**
 * @}
 */
