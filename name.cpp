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
    // SoftDevice retains the advertising data pointer. Alternate buffers for repeated calls.
    static uint8_t payload[2][31];
    static unsigned activeBuffer = 0;
    static const char *STORAGE_KEY = "bleName";
    // CODAL uses tag 1; first advertising set is normally handle 0.
    static const uint8_t ADV_HANDLE = 0;
    static const uint8_t CONN_CFG_TAG = 1;

    static bool isPrintableName(const uint8_t *bytes, int len) {
        if (len < 1 || len > 26) return false;
        for (int i = 0; i < len; ++i)
            if (bytes[i] < 32 || bytes[i] > 126) return false;
        return true;
    }

    static int persistName(const uint8_t *bytes, int len) {
        uint8_t value[32];
        memset(value, 0, sizeof(value));
        memcpy(value, bytes, len);
        return uBit.storage.put(STORAGE_KEY, value, sizeof(value));
    }

    static int applyAdvertisingName(const uint8_t *bytes, int len) {
        ble_gap_conn_sec_mode_t permissions;
        BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(&permissions);

        uint8_t oldName[248];
        uint16_t oldLen = sizeof(oldName);
        uint32_t rc = sd_ble_gap_device_name_get(oldName, &oldLen);
        if (rc != NRF_SUCCESS) return 1000 + (int)rc;

        rc = sd_ble_gap_device_name_set(&permissions, bytes, len);
        if (rc != NRF_SUCCESS) return 2000 + (int)rc;

        unsigned next = 1 - activeBuffer;
        uint8_t *p = payload[next];
        p[0] = 2;
        p[1] = 0x01;
        p[2] = 0x06;
        p[3] = (uint8_t)(len + 1);
        p[4] = 0x09; // Complete Local Name
        memcpy(p + 5, bytes, len);

        ble_gap_adv_data_t data = {};
        data.adv_data.p_data = p;
        data.adv_data.len = (uint16_t)(len + 5);

        const bool connected = ble_conn_state_peripheral_conn_count() != 0;
        // While connected, advertising is already stopped. Otherwise stop so configure can run.
        if (!connected)
            sd_ble_gap_adv_stop(ADV_HANDLE);

        uint8_t handle = ADV_HANDLE;
        // NULL parameters preserve the existing advertising configuration.
        rc = sd_ble_gap_adv_set_configure(&handle, &data, NULL);
        if (rc != NRF_SUCCESS) {
            sd_ble_gap_device_name_set(&permissions, oldName, oldLen);
            return 3000 + (int)rc;
        }

        activeBuffer = next;

        // Restart advertising so scanners see the new name immediately when idle.
        if (!connected) {
            rc = sd_ble_gap_adv_start(handle, CONN_CFG_TAG);
            if (rc != NRF_SUCCESS && rc != NRF_ERROR_INVALID_STATE)
                return 4000 + (int)rc;
        }
        return 0;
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
