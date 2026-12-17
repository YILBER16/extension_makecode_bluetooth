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
    // SoftDevice requires word-aligned advertising buffers (else NRF_ERROR_INTERNAL / INVALID_ADDR).
    alignas(4) static uint8_t payloadAdv[2][32];
    alignas(4) static uint8_t payloadRsp[2][32];
    static unsigned activeBuffer = 0;
    static const char *STORAGE_KEY = "bleName";
    static const uint8_t CONN_CFG_TAG = 1;
    static const int APPLY_ATTEMPTS = 10;
    static const int APPLY_DELAY_MS = 100;

    // Nordic UART Service UUID (little-endian)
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
                if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
                if (c != needle[j]) {
                    ok = false;
                    break;
                }
            }
            if (ok) return true;
        }
        return false;
    }

    // Prefer "BBC micro:bit [id]" when it fits in advertising (max 26 name bytes).
    static int buildPublicName(const uint8_t *input, int inLen, uint8_t *out, int outMax) {
        if (containsMicrobit(input, inLen)) {
            if (inLen > outMax) return -1;
            memcpy(out, input, inLen);
            return inLen;
        }
        const char *prefix = "BBC micro:bit [";
        const int prefixLen = 15;
        const int total = prefixLen + inLen + 1;
        if (total <= outMax) {
            memcpy(out, prefix, prefixLen);
            memcpy(out + prefixLen, input, inLen);
            out[prefixLen + inLen] = ']';
            return total;
        }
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
        uint8_t publicName[26];
        const int publicLen = buildPublicName(bytes, len, publicName, (int)sizeof(publicName));
        if (publicLen < 1) return -1;

        unsigned next = 1 - activeBuffer;
        uint8_t *adv = payloadAdv[next];
        uint8_t *rsp = payloadRsp[next];

        // Adv PDU: Flags + Complete Local Name (what Windows / scanners show).
        adv[0] = 2;
        adv[1] = 0x01;
        adv[2] = 0x06;
        adv[3] = (uint8_t)(publicLen + 1);
        adv[4] = 0x09;
        memcpy(adv + 5, publicName, publicLen);

        // Scan response: UART UUID for App Inventor / Kodular.
        rsp[0] = 17;
        rsp[1] = 0x06;
        memcpy(rsp + 2, NUS_UUID_LE, 16);

        ble_gap_adv_data_t data = {};
        data.adv_data.p_data = adv;
        data.adv_data.len = (uint16_t)(publicLen + 5);
        data.scan_rsp_data.p_data = rsp;
        data.scan_rsp_data.len = 18;

        const bool connected = ble_conn_state_peripheral_conn_count() != 0;

        // Stop before reconfigure. Do NOT require GAP device_name_set: CODAL uses
        // VLOC_USER into a ManagedString buffer and sd_ble_gap_device_name_set often
        // returns NRF_ERROR_INTERNAL (2003) without changing the advertised name.
        if (!connected) {
            uBit.bleManager.stopAdvertising();
            fiber_sleep(40);
        }

        uint8_t handle = 0;
        uint32_t rc = sd_ble_gap_adv_set_configure(&handle, &data, NULL);
        if (rc != NRF_SUCCESS) {
            // Fallback: name only (no scan-response UUID).
            ble_gap_adv_data_t dataNameOnly = {};
            dataNameOnly.adv_data.p_data = adv;
            dataNameOnly.adv_data.len = (uint16_t)(publicLen + 5);
            handle = 0;
            rc = sd_ble_gap_adv_set_configure(&handle, &dataNameOnly, NULL);
            if (rc != NRF_SUCCESS)
                return 3000 + (int)rc;
        }

        activeBuffer = next;

        // Best-effort GAP update; ignore failures (advertising name is what matters).
        ble_gap_conn_sec_mode_t permissions;
        BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(&permissions);
        uint8_t oldName[248];
        uint16_t oldLen = sizeof(oldName);
        if (sd_ble_gap_device_name_get(oldName, &oldLen) == NRF_SUCCESS) {
            uint16_t gapLen = (uint16_t)len;
            if (gapLen > oldLen) gapLen = oldLen;
            if (gapLen > 0)
                sd_ble_gap_device_name_set(NULL, bytes, gapLen);
        }

        if (!connected) {
            uBit.bleManager.advertise();
            fiber_sleep(20);
        }
        return 0;
    }

    static int applyAdvertisingName(const uint8_t *bytes, int len) {
        int last = -1;
        for (int attempt = 0; attempt < APPLY_ATTEMPTS; ++attempt) {
            last = applyAdvertisingNameOnce(bytes, len);
            if (last == 0) return 0;
            if (last == -1) return last;
            fiber_sleep(APPLY_DELAY_MS);
        }
        return last;
    }
#endif

    //%
    int buildId() {
        // Bump whenever native rename logic changes (verify on device with showNumber).
        return 33;
    }

    //%
    int setName(String name) {
#if MICROBIT_CODAL
        if (!name) return -1;
        // Use MakeCode's UTF8 accessors (do not read ->ascii directly).
        const char *raw = name->getUTF8Data();
        const int len = (int)name->getUTF8Size();
        if (!raw) return -1;
        const uint8_t *bytes = (const uint8_t *)raw;
        if (!isPrintableName(bytes, len)) return -1;

        const int applied = applyAdvertisingName(bytes, len);
        if (applied == 0)
            persistName(bytes, len);
        // Remap legacy 2000-range so a cached old build is obvious if it reappears.
        if (applied >= 2000 && applied < 3000)
            return 8000 + (applied - 2000);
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
