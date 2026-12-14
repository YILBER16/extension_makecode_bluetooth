//% color=#1456A0 icon="\uf294" block="PROGRAMATE BLE"
namespace programateBLE {
    /** Changes the advertised name at startup. 0 = accepted; -100 = simulation. */
    //% blockId=programate_ble_set_name block="set Bluetooth name to $name" name.defl="RC-01"
    //% shim=programateBLE::setName
    export function setName(name: string): number {
        return -100
    }
}
