# Red CAN de tres nodos ESP32 con monitoreo en la nube

Tres ESP32 se comunican por un **bus CAN** como en una red industrial o automotriz: un nodo lee sensores, otro mueve actuadores y el tercero funciona como **gateway**, que escucha todo el bus y publica los datos por **MQTT** en **ThingsBoard Cloud**, donde se ven en un dashboard en tiempo real.

Proyecto final de Procesos Avanzados de Comunicaciones, Ingeniería Mecatrónica, IPN UPIIH.

<p align="center">
  <img src="docs/fotos/circuito.jpg" width="48%" alt="Los tres nodos ESP32 en la protoboard, cada uno con su transceptor CAN y su convertidor de niveles"/>
  <img src="docs/fotos/prueba_dht11.jpg" width="29%" alt="Tocando el sensor DHT11 mientras la humedad sube en el dashboard"/>
</p>

## Arquitectura

```
 Nodo 1 · sensores            Nodo 2 · actuadores           Nodo 3 · gateway
 potenciómetro, botón,        LED 1 (PWM) y LED 2           escucha todo el bus
 DHT11                        (encendido / apagado)                │
      │                              │                             │ Wi-Fi + MQTT
 TJA1051 ═══════════════════ TJA1051 ═══════════════════ TJA1051   ▼
          bus CAN 500 kbit/s · 120 Ω en cada extremo        ThingsBoard Cloud
```

Cada ESP32 usa su controlador CAN interno (**TWAI**) con un transceptor **TJA1051** y un convertidor de niveles **TXS0108E**.

## Mensajes en el bus

| ID | Bytes | Contenido | Periodo |
|---|---|---|---|
| `0x100` | 2 | Potenciómetro 0 a 4095 (byte alto, byte bajo) | 100 ms |
| `0x101` | 1 | Estado del LED 2: 0 apagado, 1 encendido | 500 ms y al pulsar |
| `0x102` | 3 | Temperatura × 10 (entero de 16 bits) + humedad (1 byte) | 2 s |

- El ADC es de 12 bits, así que el potenciómetro no cabe en un byte: se envía como `valor >> 8` y `valor & 0xFF` y el receptor lo une con `(data[0] << 8) | data[1]`.
- La temperatura se multiplica por 10 y viaja como entero con signo, para conservar un decimal sin usar punto flotante (25.8 °C se envía como 258).
- Un ID menor tiene más prioridad en el arbitraje del bus: el potenciómetro, que cambia más rápido, gana.
- Si un nodo cae en *bus-off* por errores, se recupera solo con `twai_initiate_recovery()`.

## En funcionamiento

<p align="center">
  <img src="docs/fotos/dashboard.jpg" width="80%" alt="Dashboard de ThingsBoard con temperatura, humedad, potenciómetro e histórico"/>
</p>

El dashboard muestra la temperatura y la humedad con medidores, el potenciómetro en una barra, el estado del LED y un histórico de la última hora.

<p align="center">
  <img src="docs/fotos/dashboard_potenciometro.jpg" width="30%" alt="Potenciómetro al máximo: el dashboard marca 4095"/>
  <img src="docs/fotos/nodo2_leds.jpg" width="33%" alt="Nodo 2: LED 1 a brillo completo y LED 2 apagado"/>
  <img src="docs/fotos/gateway.jpg" width="35%" alt="Nodo 3, el gateway, conectado al bus"/>
</p>

Con el potenciómetro al máximo el dashboard recibe 4095 y el LED 1 del nodo 2 enciende a brillo completo, mientras el LED 2 sigue apagado porque el botón no está presionado. Al tocar el DHT11 la humedad sube en el dashboard en pocos segundos.

## Archivos

| Carpeta | Nodo |
|---|---|
| [`nodo1_pot_tx/`](nodo1_pot_tx) | Lee el potenciómetro (GPIO34), el botón (GPIO27) y el DHT11 (GPIO4), y transmite los tres mensajes |
| [`nodo2_led_rx/`](nodo2_led_rx) | Recibe `0x100` y `0x101`: brillo del LED 1 (GPIO25) y estado del LED 2 (GPIO26) |
| [`nodo3_gateway_tb/`](nodo3_gateway_tb) | Recibe todo, arma un JSON y lo publica en `v1/devices/me/telemetry` |

En los tres nodos el transceptor va en GPIO21 (TX) y GPIO22 (RX).

## Cómo probarlo

1. Arduino IDE con el paquete **esp32** de Espressif y las bibliotecas **DHT sensor library** (Adafruit) y **PubSubClient**.
2. En ThingsBoard crea un dispositivo y copia su *Access Token*.
3. En `nodo3_gateway_tb.ino` escribe tu red Wi-Fi de 2.4 GHz, su contraseña y el token (vienen con valores de ejemplo).
4. Sube cada programa a su ESP32 y une los tres transceptores con el par CANH y CANL, con 120 Ω en los dos extremos.

La conexión con el broker también se puede probar sin el ESP32, con `mosquitto_pub` desde Windows o desde un contenedor Docker; el reporte trae los comandos.

## Documentación

El [reporte técnico](docs/reporte_red_can.pdf) cubre la capa física de CAN, la trama, el arbitraje y el manejo de errores, el controlador TWAI, MQTT y ThingsBoard, las conexiones de cada nodo y las pruebas.
