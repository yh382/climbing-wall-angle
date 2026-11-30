// bringup/ams_test/src/ble_hid.cpp  说明见 ble_hid.h
#include "ble_hid.h"

#include <Arduino.h>
#include <string.h>

#include "host/ble_hs.h"
#include "logtee.h"   // 日志同时从 USB 口和 UART 口出（要放在所有 include 后面）

namespace blehid {

// 报告描述符：Consumer Control，报告号 1，三个位（播放/暂停、音量+、音量−）+ 5 位填充
static const uint8_t REPORT_MAP[] = {0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x25, 0x01,
                                     0x75, 0x01, 0x95, 0x03, 0x09, 0xCD, 0x09, 0xE9, 0x09, 0xEA, 0x81, 0x02,
                                     0x95, 0x05, 0x81, 0x03, 0xC0};
static const uint8_t HID_INFO[] = {0x11, 0x01, 0x00, 0x02};   // HID 1.11，无国家码，可被唤醒连接
static const uint8_t REPORT_REF[] = {0x01, 0x01};             // 报告号 1，输入报告
static const uint8_t PNP_ID[] = {0x02, 0xE5, 0x02, 0x01, 0x00, 0x01, 0x00};   // USB 厂商号 0x02E5（乐鑫），产品 1，版本 1
static const char* MAKER = "Tensio Lab";
static uint8_t report = 0, battery = 100;

enum : intptr_t { A_INFO = 1, A_MAP, A_CP, A_REPORT, A_REPREF, A_PNP, A_MAKER, A_BATT };

static int access(uint16_t, uint16_t, struct ble_gatt_access_ctxt* ctxt, void* arg) {
  if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR && ctxt->op != BLE_GATT_ACCESS_OP_READ_DSC) return 0;   // 写控制点：忽略
  const void* d = nullptr;
  int n = 0;
  switch ((intptr_t)arg) {
    case A_INFO: d = HID_INFO; n = sizeof HID_INFO; break;
    case A_MAP: d = REPORT_MAP; n = sizeof REPORT_MAP; break;
    case A_REPORT: d = &report; n = 1; break;
    case A_REPREF: d = REPORT_REF; n = sizeof REPORT_REF; break;
    case A_PNP: d = PNP_ID; n = sizeof PNP_ID; break;
    case A_MAKER: d = MAKER; n = strlen(MAKER); break;
    case A_BATT: d = &battery; n = 1; break;
    default: return BLE_ATT_ERR_UNLIKELY;
  }
  return os_mbuf_append(ctxt->om, d, n) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static const ble_uuid16_t U_HID = BLE_UUID16_INIT(0x1812), U_INFO = BLE_UUID16_INIT(0x2A4A), U_MAP = BLE_UUID16_INIT(0x2A4B),
                          U_CP = BLE_UUID16_INIT(0x2A4C), U_REPORT = BLE_UUID16_INIT(0x2A4D), U_REPREF = BLE_UUID16_INIT(0x2908),
                          U_DIS = BLE_UUID16_INIT(0x180A), U_PNP = BLE_UUID16_INIT(0x2A50), U_MAKER = BLE_UUID16_INIT(0x2A29),
                          U_BAS = BLE_UUID16_INIT(0x180F), U_BATT = BLE_UUID16_INIT(0x2A19);

static struct ble_gatt_dsc_def repDsc[2];
static struct ble_gatt_chr_def hidChr[5], disChr[3], basChr[2];
static struct ble_gatt_svc_def svcs[4];
static uint16_t reportHandle, battHandle;

static void chr(ble_gatt_chr_def& c, const ble_uuid16_t& u, intptr_t a, ble_gatt_chr_flags f) {
  memset(&c, 0, sizeof c);
  c.uuid = &u.u;
  c.access_cb = access;
  c.arg = (void*)a;
  c.flags = f;
}

void registerServices() {
  const ble_gatt_chr_flags RE = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC;   // 加密才能读：iPhone 读的时候会弹配对
  memset(repDsc, 0, sizeof repDsc);
  repDsc[0].uuid = &U_REPREF.u;
  repDsc[0].att_flags = BLE_ATT_F_READ | BLE_ATT_F_READ_ENC;
  repDsc[0].access_cb = access;
  repDsc[0].arg = (void*)A_REPREF;

  chr(hidChr[0], U_INFO, A_INFO, RE);
  chr(hidChr[1], U_MAP, A_MAP, RE);
  chr(hidChr[2], U_CP, A_CP, BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC);
  chr(hidChr[3], U_REPORT, A_REPORT, RE | BLE_GATT_CHR_F_NOTIFY);
  hidChr[3].descriptors = repDsc;
  hidChr[3].val_handle = &reportHandle;
  memset(&hidChr[4], 0, sizeof hidChr[4]);

  chr(disChr[0], U_PNP, A_PNP, BLE_GATT_CHR_F_READ);
  chr(disChr[1], U_MAKER, A_MAKER, BLE_GATT_CHR_F_READ);
  memset(&disChr[2], 0, sizeof disChr[2]);

  chr(basChr[0], U_BATT, A_BATT, BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY);
  basChr[0].val_handle = &battHandle;
  memset(&basChr[1], 0, sizeof basChr[1]);

  memset(svcs, 0, sizeof svcs);
  svcs[0].type = BLE_GATT_SVC_TYPE_PRIMARY; svcs[0].uuid = &U_HID.u; svcs[0].characteristics = hidChr;
  svcs[1].type = BLE_GATT_SVC_TYPE_PRIMARY; svcs[1].uuid = &U_DIS.u; svcs[1].characteristics = disChr;
  svcs[2].type = BLE_GATT_SVC_TYPE_PRIMARY; svcs[2].uuid = &U_BAS.u; svcs[2].characteristics = basChr;

  int rc = ble_gatts_count_cfg(svcs);
  if (rc == 0) rc = ble_gatts_add_svcs(svcs);
  Serial.printf("[hid] 遥控器服务%s（rc=%d）\n", rc == 0 ? "已注册" : "注册失败", rc);
}

}  // namespace blehid
