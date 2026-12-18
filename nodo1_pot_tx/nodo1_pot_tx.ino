// NODO 1 - Lee potenciometro, push button y DHT11, y los envia por CAN
//   ID 0x100 -> potenciometro (2 bytes, 0-4095)           cada 100 ms
//   ID 0x101 -> estado del LED 2 que controla el boton (1 byte: 0/1)  al cambiar y cada 500 ms
//   ID 0x102 -> temperatura x10 (2 bytes, con signo) + humedad (1 byte)  cada 2 s
// Pines: CAN TX=GPIO21, CAN RX=GPIO22, Pot=GPIO34, Boton=GPIO27 (a GND), DHT11=GPIO4
// Librerias: "DHT sensor library" de Adafruit (+ "Adafruit Unified Sensor")
#include "driver/twai.h"
#include <DHT.h>

#define CAN_TX    GPIO_NUM_21
#define CAN_RX    GPIO_NUM_22
#define POT_PIN   34
#define BTN_PIN   27
#define DHT_PIN   4
#define DHT_TYPE  DHT11

#define ID_POT    0x100
#define ID_BTN    0x101
#define ID_TEMP   0x102

DHT dht(DHT_PIN, DHT_TYPE);

bool estadoLed2 = false;          // se invierte cada vez que se presiona el boton
bool ultimoBoton = HIGH;
unsigned long tRebote = 0, tPot = 0, tBtn = 0, tTemp = 0;

void enviarCAN(uint32_t id, uint8_t *datos, uint8_t len) {
  twai_message_t msg = {};
  msg.identifier = id;
  msg.data_length_code = len;
  memcpy(msg.data, datos, len);
  if (twai_transmit(&msg, pdMS_TO_TICKS(20)) != ESP_OK) {
    Serial.printf("Fallo al enviar ID 0x%03X\n", id);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(BTN_PIN, INPUT_PULLUP);   // boton entre GPIO27 y GND
  dht.begin();

  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX, CAN_RX, TWAI_MODE_NORMAL);
  twai_timing_config_t  t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t  f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) == ESP_OK && twai_start() == ESP_OK) {
    Serial.println("CAN iniciado a 500 kbps");
  } else {
    Serial.println("ERROR al iniciar CAN");
    while (true) delay(1000);
  }
}

void loop() {
  unsigned long ahora = millis();

  // --- Boton con antirrebote: cada pulsacion cambia el estado del LED 2 ---
  bool lectura = digitalRead(BTN_PIN);
  if (lectura != ultimoBoton && ahora - tRebote > 50) {
    tRebote = ahora;
    ultimoBoton = lectura;
    if (lectura == LOW) {                 // se acaba de presionar
      estadoLed2 = !estadoLed2;
      uint8_t d[1] = { (uint8_t)estadoLed2 };
      enviarCAN(ID_BTN, d, 1);            // se manda de inmediato
      tBtn = ahora;
      Serial.printf("Boton -> LED2 = %d\n", estadoLed2);
    }
  }

  // --- Potenciometro cada 100 ms ---
  if (ahora - tPot >= 100) {
    tPot = ahora;
    uint16_t valor = analogRead(POT_PIN);
    uint8_t d[2] = { (uint8_t)(valor >> 8), (uint8_t)(valor & 0xFF) };
    enviarCAN(ID_POT, d, 2);
  }

  // --- Estado del boton cada 500 ms (por si algun nodo se reinicia) ---
  if (ahora - tBtn >= 500) {
    tBtn = ahora;
    uint8_t d[1] = { (uint8_t)estadoLed2 };
    enviarCAN(ID_BTN, d, 1);
  }

  // --- Temperatura y humedad cada 2 s (el DHT11 no lee mas rapido) ---
  if (ahora - tTemp >= 2000) {
    tTemp = ahora;
    float temp = dht.readTemperature();
    float hum  = dht.readHumidity();
    if (isnan(temp) || isnan(hum)) {
      Serial.println("Error leyendo el DHT11 (revisa cableado)");
    } else {
      int16_t t10 = (int16_t)(temp * 10);
      uint8_t d[3] = { (uint8_t)(t10 >> 8), (uint8_t)(t10 & 0xFF), (uint8_t)hum };
      enviarCAN(ID_TEMP, d, 3);
      Serial.printf("Temp = %.1f C  Hum = %.0f %%  Pot = %u  LED2 = %d\n",
                    temp, hum, analogRead(POT_PIN), estadoLed2);
    }
  }

  // Recuperacion automatica si el bus entra en BUS-OFF
  twai_status_info_t st;
  twai_get_status_info(&st);
  if (st.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
  else if (st.state == TWAI_STATE_STOPPED) twai_start();
}
