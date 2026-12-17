//% color=#1456A0 icon="\uf294" block="PROGRAMATE BLE" weight=95
namespace programateBLE {
    let remoteRenameReady = false

    /** Native build stamp. Device must show 33 for v0.3.3+. If -100, C++ shim is not linked. */
    //% blockId=programate_ble_build_id block="BLE name build id"
    //% weight=50
    //% shim=programateBLE::buildId
    export function buildId(): number {
        return -100
    }

    /** Sets name (e.g. RC-01). Advertises as BBC micro:bit [RC-01] with UART UUID for App Inventor. */
    //% blockId=programate_ble_set_name block="set Bluetooth name to %name"
    //% name.defl="RC-01"
    //% weight=100
    //% shim=programateBLE::setName
    export function setName(name: string): number {
        return -100
    }

    /**
     * Recommended for shared classroom projects.
     * Starts UART, forces the new name with retries (overwrites any previous saved name).
     * Returns 0 on success.
     */
    //% blockId=programate_ble_ensure_name block="ensure robot Bluetooth name %name"
    //% name.defl="RC-01"
    //% weight=110
    export function ensureRobotName(name: string): number {
        bluetooth.startUartService()
        // Give SoftDevice a moment after UART/advertising start.
        basic.pause(200)

        // Do not treat -100 as success: that is the simulator stub / missing native shim.
        let code = setName(name)
        if (code == 0) {
            return code
        }

        // Extra TypeScript-level retries (C++ also retries internally).
        for (let i = 0; i < 6; i++) {
            basic.pause(200)
            code = setName(name)
            if (code == 0) {
                return code
            }
        }
        return code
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
        // Simulator no-op (shim runs on device).
        return
    }

    /**
     * Starts UART and accepts rename commands over Bluetooth.
     * Send NAME:RC-01 (newline) to set; GETNAME to read the saved name.
     */
    //% blockId=programate_ble_enable_remote block="enable Bluetooth rename over UART"
    //% weight=95
    export function enableBluetoothRename(): void {
        if (remoteRenameReady) {
            return
        }
        remoteRenameReady = true
        bluetooth.startUartService()
        bluetooth.onUartDataReceived(serial.delimiters(Delimiters.NewLine), function () {
            let line = bluetooth.uartReadUntil(serial.delimiters(Delimiters.NewLine))
            handleRenameCommand(stripEnds(line))
        })
    }

    function stripEnds(s: string): string {
        let start = 0
        let end = s.length
        while (start < end) {
            let c = s.charAt(start)
            if (c != " " && c != "\r" && c != "\t") {
                break
            }
            start++
        }
        while (end > start) {
            let c = s.charAt(end - 1)
            if (c != " " && c != "\r" && c != "\t") {
                break
            }
            end--
        }
        return s.substr(start, end - start)
    }

    function handleRenameCommand(line: string): void {
        if (line.length == 0) {
            return
        }

        if (line == "GETNAME" || line == "GET") {
            let saved = getSavedName()
            if (saved.length > 0) {
                bluetooth.uartWriteLine("NAME:" + saved)
            } else {
                bluetooth.uartWriteLine("NAME:")
            }
            return
        }

        let newName = ""
        if (line.length >= 5 && line.substr(0, 5) == "NAME:") {
            newName = stripEnds(line.substr(5))
        } else if (line.length >= 8 && line.substr(0, 8) == "SETNAME ") {
            newName = stripEnds(line.substr(8))
        } else {
            return
        }

        let code = setName(newName)
        if (code == 0) {
            bluetooth.uartWriteLine("OK:0")
        } else {
            bluetooth.uartWriteLine("ERR:" + code)
        }
    }
}
