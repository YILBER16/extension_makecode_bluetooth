// Project settings: Bluetooth → No Pairing Required (open). micro:bit V2 only.
bluetooth.startUartService()

// Restore last remote/local name if present; otherwise set a default.
let resultado = programateBLE.applySavedName()
if (resultado == -4) {
    resultado = programateBLE.setName("RC-01")
}

// Accept NAME:RC-02 / GETNAME over Bluetooth UART (nRF Connect, etc.).
programateBLE.enableBluetoothRename()

if (resultado == 0) {
    basic.showIcon(IconNames.Yes)
} else {
    basic.showNumber(resultado)
}

bluetooth.onBluetoothConnected(function () {
    basic.showIcon(IconNames.Heart)
})
bluetooth.onBluetoothDisconnected(function () {
    // New advertising name is active after disconnect if it was changed while connected.
    basic.showString(programateBLE.getSavedName())
})

basic.forever(function () {
    basic.pause(100)
})
