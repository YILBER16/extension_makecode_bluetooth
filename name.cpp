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
    // SoftDevice retains the data pointer. Alternate buffers for repeated calls.
    static uint8_t payload[2][31];
    static unsigned activeBuffer = 0;
#endif
    int setName(String name) {
#if MICROBIT_CODAL
        const int len = name->ascii.length;
        if (len < 1 || len > 26) return -1;
        const uint8_t *bytes = (const uint8_t*)name->ascii.data;
        for (int i = 0; i < len; ++i)
            if (bytes[i] < 32 || bytes[i] > 126) return -1;
        if (ble_conn_state_peripheral_conn_count() != 0) return -2;
        // Experimental: stock CODAL uses the first advertising set (handle 0).
        // Do not allocate a new set or restart the manager.
        uint8_t handle = 0;
        uint8_t oldName[248];
        uint16_t oldLen = sizeof(oldName);
        uint32_t rc = sd_ble_gap_device_name_get(oldName, &oldLen);
        if (rc != NRF_SUCCESS) return 1000 + rc;
        ble_gap_conn_sec_mode_t permissions;
        BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(&permissions);
        rc = sd_ble_gap_device_name_set(&permissions, bytes, len);
        if (rc != NRF_SUCCESS) return 2000 + rc;
        unsigned next = 1 - activeBuffer;
        uint8_t *p = payload[next];
        p[0] = 2; p[1] = 0x01; p[2] = 0x06;
        p[3] = len + 1; p[4] = 0x09;
        memcpy(p + 5, bytes, len);
        ble_gap_adv_data_t data = {};
        data.adv_data.p_data = p;
        data.adv_data.len = len + 5;
        // NULL parameters preserve the existing advertising configuration.
        rc = sd_ble_gap_adv_set_configure(&handle, &data, NULL);
        if (rc != NRF_SUCCESS) {
            sd_ble_gap_device_name_set(&permissions, oldName, oldLen);
            return 3000 + rc;
        }
        activeBuffer = next;
        return 0;
#else
        return -3;
#endif
    }
}
