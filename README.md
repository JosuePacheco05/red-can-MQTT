# Red CAN de tres nodos ESP32 con monitoreo en ThingsBoard

Tres ESP32 en un bus CAN a 500 kbit/s: el nodo 1 lee sensores, el nodo 2 mueve dos LEDs y el nodo 3 es un gateway que escucha todo el bus y lo publica por MQTT en ThingsBoard Cloud.

Proyecto final de Procesos Avanzados de Comunicaciones, Ingeniería Mecatrónica, IPN UPIIH. Proyecto individual.

<p align="center">
  <img src="docs/fotos/circuito.jpg" width="48%" alt="Los tres nodos ESP32 en la protoboard, cada uno con su transceptor CAN y su convertidor de niveles"/>
  <img src="docs/fotos/dashboard.jpg" width="48%" alt="Dashboard de ThingsBoard con temperatura, humedad, potenciómetro e histórico"/>
</p>

<p align="center">
  <a href="docs/video.mp4"><img src="docs/video_portada.jpg" width="35%" alt="Red CAN y tablero de ThingsBoard"/></a>
  <br><sub>▶ Video en funcionamiento</sub>
</p>

```
 Nodo 1 · sensores            Nodo 2 · actuadores           Nodo 3 · gateway
 potenciómetro, botón,        LED 1 (PWM) y LED 2           escucha todo el bus
 DHT11                        (encendido / apagado)                │
      │                              │                             │ Wi-Fi + MQTT
 TJA1051 ═══════════════════ TJA1051 ═══════════════════ TJA1051   ▼
          bus CAN 500 kbit/s · 120 Ω en cada extremo        ThingsBoard Cloud
```

## Requisitos

**Hardware**

- 3 × ESP32 DevKit (se usa el controlador CAN interno, TWAI)
- 3 × transceptor CAN TJA1051 y 3 × convertidor de niveles TXS0108E
- 2 × resistencia de 120 Ω para terminar el bus
- Nodo 1: potenciómetro de 10 kΩ, push button y sensor DHT11
- Nodo 2: 2 LEDs con resistencia de 220 Ω
- Red Wi-Fi de 2.4 GHz para el nodo 3

**Software**

- Arduino IDE 2 con el paquete **esp32** de Espressif (versión 2.0 o más nueva, por `analogWrite`)
- Bibliotecas: **DHT sensor library** y **Adafruit Unified Sensor** (nodo 1), **PubSubClient** (nodo 3)
- Una cuenta de ThingsBoard Cloud con un dispositivo creado

## Conexiones

En los tres nodos el ESP32 habla con su TJA1051 a través del TXS0108E:

| ESP32 | Va a |
|---|---|
| GPIO21 | TXD del transceptor (TX de CAN) |
| GPIO22 | RXD del transceptor (RX de CAN) |
| CANH / CANL | Par común a los tres nodos, con 120 Ω entre CANH y CANL en los dos extremos |

| Nodo | Pin | Periférico |
|---|---|---|
| 1 | GPIO34 | Cursor del potenciómetro |
| 1 | GPIO27 | Botón a GND (usa el pull-up interno) |
| 1 | GPIO4 | Datos del DHT11 |
| 2 | GPIO25 | LED 1 (brillo por PWM) |
| 2 | GPIO26 | LED 2 (encendido / apagado) |

## Cómo correrlo

1. Clona el repositorio:
   ```
   git clone https://github.com/JosuePacheco05/red-can-MQTT.git
   ```
2. En ThingsBoard crea un dispositivo y copia su **Access Token**.
3. Abre `nodo3_gateway_tb/nodo3_gateway_tb.ino` y llena los datos de conexión (vienen con valores de ejemplo):
   ```cpp
   const char* WIFI_SSID = "TU_RED_WIFI_2.4GHz";
   const char* WIFI_PASS = "TU_CONTRASENA";
   const char* TB_TOKEN  = "TU_ACCESS_TOKEN";
   ```
4. Sube cada carpeta a su ESP32 (placa *ESP32 Dev Module*): `nodo1_pot_tx`, `nodo2_led_rx` y `nodo3_gateway_tb`.
5. Abre el monitor serie del nodo 3 a **115200 baudios**. Debe imprimir `Wi-Fi OK`, luego `Conectando a ThingsBoard... OK` y una línea `Publicado: {...}` cada segundo.
6. En ThingsBoard, en la pestaña *Latest telemetry* del dispositivo, aparecen las claves que publica el gateway.

## Mensajes en el bus

| ID | Bytes | Contenido | Periodo |
|---|---|---|---|
| `0x100` | 2 | Potenciómetro 0 a 4095 (byte alto, byte bajo) | 100 ms |
| `0x101` | 1 | Estado del LED 2: 0 apagado, 1 encendido | 500 ms y al pulsar |
| `0x102` | 3 | Temperatura × 10 (entero de 16 bits con signo) + humedad (1 byte) | 2 s |

El potenciómetro va en dos bytes porque el ADC es de 12 bits; la temperatura va × 10 para conservar un decimal sin mandar flotantes. El ID más bajo gana el arbitraje, así que el potenciómetro tiene prioridad.

## Telemetría en ThingsBoard

El nodo 3 publica cada segundo en `v1/devices/me/telemetry`:

```json
{"pot": 4095, "brillo": 255, "led2": 0, "temperatura": 25.8, "humedad": 48}
```

`temperatura` y `humedad` solo aparecen cuando ya llegó al menos un mensaje `0x102`.

## Si algo no funciona

- **El nodo 3 se queda en "Conectando a Wi-Fi":** el ESP32 solo ve redes de 2.4 GHz.
- **`fallo (rc=5)` al conectar a ThingsBoard:** el token está mal copiado.
- **No llegan mensajes entre nodos:** revisa que CANH y CANL no estén cruzados y que haya 120 Ω en los dos extremos (con todo apagado, entre CANH y CANL se miden unos 60 Ω).
- **Un nodo deja de transmitir:** si cae en *bus-off* por errores, el nodo 1 se recupera solo con `twai_initiate_recovery()`; los otros dos se reinician con el botón EN.

## Estructura

```
nodo1_pot_tx/       potenciómetro, botón y DHT11 -> bus CAN
nodo2_led_rx/       bus CAN -> LED 1 (PWM) y LED 2
nodo3_gateway_tb/   bus CAN -> JSON -> MQTT -> ThingsBoard
docs/fotos/         fotos del montaje y del dashboard
docs/reporte_red_can.pdf
```

## Documentación

El [reporte técnico](docs/reporte_red_can.pdf) explica la capa física de CAN, la trama, el arbitraje, el manejo de errores, el controlador TWAI, MQTT y las pruebas.
