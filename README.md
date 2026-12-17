# PROGRAMATE BLE Name 0.2.4

Cambia el nombre Bluetooth anunciado de una **micro:bit V2** desde el programa o por Bluetooth UART. Pensado para proyectos compartidos (aula / Kodular).

## Requisitos

- Solo micro:bit **V2** (CODAL).
- Extension Bluetooth oficial de MakeCode.
- Project Settings -> Bluetooth: **No Pairing Required**.
- En dependencies del proyecto: `github:YILBER16/extension_makecode_bluetooth#v0.2.4`

## Uso recomendado (proyectos compartidos)

```javascript
bluetooth.startUartService()
let r = programateBLE.ensureRobotName("RC-01")
if (r != 0) basic.showNumber(r)
```

`ensureRobotName` inicia UART, espera a que el stack BLE este listo y reintenta el cambio de nombre. Publica como `BBC micro:bit [RC-01]` e incluye el UUID UART para App Inventor/Kodular.

## Bloques

| Bloque | Descripcion |
|--------|-------------|
| `ensure robot Bluetooth name ...` | **Usar este** en proyectos compartidos (reintentos) |
| `set Bluetooth name to ...` | Cambia el nombre ahora y lo guarda en flash |
| `enable Bluetooth rename over UART` | Escucha comandos por UART BLE |
| `apply saved Bluetooth name` | Aplica el nombre guardado (tras reset) |
| `saved Bluetooth name` | Lee el nombre en flash |
| `clear saved Bluetooth name` | Borra el nombre guardado |

## Protocolo UART (via Bluetooth)

Termina cada comando con salto de linea (`\n`).

| Comando | Efecto | Respuesta |
|---------|--------|-----------|
| `NAME:RC-02` | Cambia y guarda el nombre | `OK:0` o `ERR:<codigo>` |
| `SETNAME RC-02` | Igual que `NAME:` | igual |
| `GETNAME` o `GET` | Consulta el nombre guardado | `NAME:RC-02` |

## Codigos de retorno

| Codigo | Significado |
|--------|-------------|
| `0` | Aceptado |
| `-1` | Nombre invalido |
| `-3` | No compatible (no V2) |
| `-4` | No hay nombre guardado |
| `-100` | Simulador |
| `1000+` / `2000+` / `3000+` / `4000+` | Error SoftDevice (lectura/escritura GAP, publicidad, restart) |

## Notas al compartir el proyecto MakeCode

1. Fija la extension a `#v0.2.4` (no `#v0.1.0`).
2. Cada robot debe tener su propio codigo: `RC-01`, `RC-02`, ...
3. Vuelve a descargar el HEX en cada PC despues de cambiar la version.
4. Android puede cachear el nombre: olvidar dispositivo / reiniciar Bluetooth.