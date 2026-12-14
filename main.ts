//% color=#1456A0 icon="\uf294" block="PROGRAMATE BLE"
namespace programateBLE {
    let remoteRenameReady = false

    /** Changes the advertised Bluetooth name and saves it to flash. 0 = accepted; -100 = simulation. */
    //% blockId=programate_ble_set_name block="set Bluetooth name to $name" name.defl="RC-01"
    //% weight=100
    //% shim=programateBLE::setName
    export function setName(name: string): number {
        return -100
    }

    /** Applies the name previously saved in flash (e.g. after reset). -4 = none saved. */
    //% blockId=programate_ble_apply_saved block="apply saved Bluetooth name"
    //% weight=90
    //% shim=programateBLE::applySavedName
    export function applySavedName(): number {
        return -100
    }

    /** Returns the name stored in flash, or empty string if none. */
    //% blockId=programate_ble_get_saved block="saved Bluetooth name"
    //% weight=80
    //% shim=programateBLE::getSavedName
    export function getSavedName(): string {
        return ""
    }

    /** Removes the saved Bluetooth name from flash. */
    //% blockId=programate_ble_clear_saved block="clear saved Bluetooth name"
    //% weight=70
    //% shim=programateBLE::clearSavedName
    export function clearSavedName(): void {
    }

    /**
     * Starts UART and accepts rename commands over Bluetooth.
     * Send "NAME:RC-01" (newline) to set; "GETNAME" to read the saved name.
     * Replies "OK:0" / "ERR:code" or "NAME:...".
     * If renamed while connected, the new name is visible after disconnect.
     */
    //% blockId=programate_ble_enable_remote block="enable Bluetooth rename over UART"
    //% weight=95
    export function enableBluetoothRename(): void {
        if (remoteRenameReady) return
        remoteRenameReady = true
        bluetooth.startUartService()
        bluetooth.onUartDataReceived(serial.delimiters(Delimiters.NewLine), function () {
            handleRenameCommand(stripEnds(bluetooth.uartReadUntil(serial.delimiters(Delimiters.NewLine))))
        })
    }

    function stripEnds(s: string): string {
        let start = 0
        let end = s.length
        while (start < end) {
            const c = s.charAt(start)
            if (c != " " && c != "\r" && c != "\t") break
            start++
        }
        while (end > start) {
            const c = s.charAt(end - 1)
            if (c != " " && c != "\r" && c != "\t") break
            end--
        }
        return s.substr(start, end - start)
    }

    function handleRenameCommand(line: string): void {
        if (!line) return

        const upper = line.toUpperCase()
        if (upper == "GETNAME" || upper == "GET") {
            const saved = getSavedName()
            bluetooth.uartWriteLine(saved.length > 0 ? "NAME:" + saved : "NAME:")
            return
        }

        let newName = ""
        if (upper.indexOf("NAME:") == 0) {
            newName = stripEnds(line.substr(5))
        } else if (upper.indexOf("SETNAME ") == 0) {
            newName = stripEnds(line.substr(8))
        } else {
            return
        }

        const code = setName(newName)
        if (code == 0) {
            bluetooth.uartWriteLine("OK:0")
        } else {
            bluetooth.uartWriteLine("ERR:" + code)
        }
    }
}
