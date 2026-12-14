bluetooth.startUartService()
let resultado = programateBLE.setName("RC-01")
if (resultado == 0) {
    basic.showIcon(IconNames.Yes)
} else {
    basic.showNumber(resultado)
}
bluetooth.onBluetoothConnected(function () {
    basic.showIcon(IconNames.Heart)
})
bluetooth.onBluetoothDisconnected(function () {
    basic.showIcon(IconNames.Square)
})
basic.forever(function () {
    basic.pause(100)
})
