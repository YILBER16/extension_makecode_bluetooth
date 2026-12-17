#include "pxt.h"
#if MICROBIT_CODAL
#include "MicroBit.h"
#include "ble.h"
#include "ble_conn_state.h"
#include "nrf_error.h"
#endif
using namespace pxt;

namespace programateBLE {

#if MICROBIT_CODAL
    // SoftDevice retains advertising pointers. Alternate buffers for repeated calls.
    static uint8_t payloadAdv[2][31];
    static uint8_t payloadRsp[2][31];
    static unsigned activeBuffer = 0;
    static const char *STORAGE_KEY = "bleName";
    static const uint8_t ADV_HANDLE = 0;
    static const uint8_t CONN_CFG_TAG = 1;
    static const int APPLY_ATTEMPTS = 8;
    static const int APPLY_DELAY_MS = 80;

    // Nordic UART Service UUID (little-endian) — required by App Inventor / Kodular BLE.
    static const uint8_t NUS_UUID_LE[16] = {
        0x9E, 0xCA, 0xDC, 0x24, 0x0E, 0xE5, 0xA9, 0xE0,
        0x93, 0xF3, 0xA3, 0xB5, 0x01, 0x00, 0x40, 0x6E
    };

    static bool isPrintableName(const uint8_t *bytes, int len) {
        if (len < 1 || len > 26) return false;
        for (int i = 0; i < len; ++i)
            if (bytes[i] < 32 || bytes[i] > 126) return false;
        return true;
    }

    static bool containsMicrobit(const uint8_t *bytes, int len) {
        const char *needle = "micro:bit";
        const int nlen = 9;
        if (len < nlen) return false;
        for (int i = 0; i <= len - nlen; ++i) {
            bool ok = true;
            for (int j = 0; j < nlen; ++j) {
                char c = (char)bytes[i + j];
                char n = needle[j];
                if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
                if (c != n) {
                    ok = false;
                    break;
                }
            }
            if (ok) return true;
        }
        return false;
    }

    // Prefer "BBC micro:bit [RC-01]" for App Inventor. If too long for ADV/scan rsp, use raw name.
    static int buildPublicName(const uint8_t *input, int inLen, uint8_t *out, int outMax) {
        if (containsMicrobit(input, inLen)) {
            if (inLen > outMax) return -1;
            memcpy(out, input, inLen);
            return inLen;
        }
        const char *prefix = "BBC micro:bit [";
        const char *suffix = "]";
        const int prefixLen = 15;
        const int suffixLen = 1;
        const int total = prefixLen + inLen + suffixLen;
        if (total <= outMax) {
            memcpy(out, prefix, prefixLen);
            memcpy(out + prefixLen, input, inLen);
            memcpy(out + prefixLen + inLen, suffix, suffixLen);
            return total;
        }
        // Fallback: advertise the short/raw name so long IDs still change on scan.
        if (inLen > outMax) return -1;
        memcpy(out, input, inLen);
        return inLen;
    }

    static int persistName(const uint8_t *bytes, int len) {
        uint8_t value[32];
        memset(value, 0, sizeof(value));
        memcpy(value, bytes, len);
        return uBit.storage.put(STORAGE_KEY, value, sizeof(value));
    }

    static int applyAdvertisingNameOnce(const uint8_t *bytes, int len) {
        // Advertising allows up to 26 name bytes (31 - flags - AD header).
        uint8_t publicName[26];
        const int publicLen = buildPublicName(bytes, len, publicName, (int)sizeof(publicName));
        if (publicLen < 1) return -1;

        ble_gap_conn_sec_mode_t permissions;
        BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(&permissions);

        uint8_t oldName[248];
        uint16_t oldLen = sizeof(oldName);
        uint32_t rc = sd_ble_gap_device_name_get(oldName, &oldLen);
        if (rc != NRF_SUCCESS) return 1000 + (int)rc;

        // CODAL fixes GAP max_len to the boot name length (often ~21 for
        // "BBC micro:bit [pavop]"). Wrapped names like
        // "BBC micro:bit [procraft-1]" (26) fail here — use the short id instead.
        uint16_t gapLen = (uint16_t)len;
        if (gapLen > oldLen) gapLen = oldLen;
        if (gapLen < 1) gapLen = 1;
        rc = sd_ble_gap_device_name_set(&permissions, bytes, gapLen);
        if (rc != NRF_SUCCESS) {
            // Last resort: keep whatever fits from the public name.
            uint16_t altLen = (uint16_t)publicLen;
            if (altLen > oldLen) altLen = oldLen;
            rc = sd_ble_gap_device_name_set(&permissions, publicName, altLen);
            if (rc != NRF_SUCCESS) return 2000 + (int)rc;
        }

        unsigned next = 1 - activeBuffer;
        uint8_t *adv = payloadAdv[next];
        uint8_t *rsp = payloadRsp[next];

        // Advertising MUST include the name: Windows Settings often ignores scan-response names
        // and keeps showing a cached label (e.g. BBC micro:bit [RC-01]).
        adv[0] = 2;
        adv[1] = 0x01;
        adv[2] = 0x06; // Flags: LE General Discoverable + BR/EDR not supported
        adv[3] = (uint8_t)(publicLen + 1);
        adv[4] = 0x09; // Complete Local Name
        memcpy(adv + 5, publicName, publicLen);

        // Scan response: Nordic UART UUID (App Inventor / Kodular ScanForService).
        rsp[0] = 17;
        rsp[1] = 0x06; // Incomplete List of 128-bit Service Class UUIDs
        memcpy(rsp + 2, NUS_UUID_LE, 16);

        ble_gap_adv_data_t data = {};
        data.adv_data.p_data = adv;
        data.adv_data.len = (uint16_t)(publicLen + 5);
        data.scan_rsp_data.p_data = rsp;
        data.scan_rsp_data.len = 18;

        const bool connected = ble_conn_state_peripheral_conn_count() != 0;
        if (!connected) {
            sd_ble_gap_adv_stop(ADV_HANDLE);
            // Brief settle after stop; SoftDevice can reject immediate reconfigure.
            fiber_sleep(20);
        }

        uint8_t handle = ADV_HANDLE;
        rc = sd_ble_gap_adv_set_configure(&handle, &data, NULL);
        if (rc != NRF_SUCCESS) {
            sd_ble_gap_device_name_set(&permissions, oldName, oldLen);
            return 3000 + (int)rc;
        }

        activeBuffer = next;

        if (!connected) {
            rc = sd_ble_gap_adv_start(handle, CONN_CFG_TAG);
            if (rc != NRF_SUCCESS && rc != NRF_ERROR_INVALID_STATE)
                return 4000 + (int)rc;
        }
        return 0;
    }

    static int applyAdvertisingName(const uint8_t *bytes, int len) {
        int last = -1;
        for (int attempt = 0; attempt < APPLY_ATTEMPTS; ++attempt) {
            last = applyAdvertisingNameOnce(bytes, len);
            if (last == 0) return 0;
            // Stack not ready / advertising busy: wait and retry.
            if (last == -1) return last;
            fiber_sleep(APPLY_DELAY_MS);
        }
        return last;
    }
#endif

    //%
    int setName(String name) {
#if MICROBIT_CODAL
        if (!name) return -1;
        const int len = name->ascii.length;
        const uint8_t *bytes = (const uint8_t *)name->ascii.data;
        if (!isPrintableName(bytes, len)) return -1;

        const int applied = applyAdvertisingName(bytes, len);
        if (applied == 0)
            persistName(bytes, len);
        return applied;
#else
        return -3;
#endif
    }

    //%
    int applySavedName() {
#if MICROBIT_CODAL
        KeyValuePair *pair = uBit.storage.get(STORAGE_KEY);
        if (!pair) return -4;

        int len = 0;
        while (len < 26 && pair->value[len] != 0) ++len;
        if (!isPrintableName(pair->value, len)) {
            delete pair;
            return -1;
        }

        uint8_t copy[27];
        memcpy(copy, pair->value, len);
        copy[len] = 0;
        delete pair;
        return applyAdvertisingName(copy, len);
#else
        return -3;
#endif
    }

    //%
    String getSavedName() {
#if MICROBIT_CODAL
        KeyValuePair *pair = uBit.storage.get(STORAGE_KEY);
        if (!pair) return PSTR("");
        String s = PSTR((char *)pair->value);
        delete pair;
        return s;
#else
        return PSTR("");
#endif
    }

    //%
    void clearSavedName() {
#if MICROBIT_CODAL
        uBit.storage.remove(STORAGE_KEY);
#endif
    }
}
