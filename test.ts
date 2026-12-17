// Project settings: Bluetooth → No Pairing Required. micro:bit V2 only.
// Shared classroom projects should use ensureRobotName (retries + UART start).

let codigo = "RC-01"
let resultado = programateBLE.ensureRobotName(codigo)

bluetooth.onUartDataReceived("#", function () {
    let orden = bluetooth.uartReadUntil("#")
    if (orden.length > 0 && orden.charAt(orden.length - 1) == "#") {
        orden = orden.substr(0, orden.length - 1)
    }
    if (orden == "p") {
        basic.showIcon(IconNames.No, 0)
    } else if (orden.length > 0) {
        basic.showString(orden.charAt(0))
    }
})

if (resultado == 0) {
    basic.showString(codigo)
} else {
    basic.showNumber(resultado)
}

bluetooth.onBluetoothConnected(function () {
    basic.showIcon(IconNames.Yes, 0)
})

bluetooth.onBluetoothDisconnected(function () {
    basic.showIcon(IconNames.Square, 0)
})
