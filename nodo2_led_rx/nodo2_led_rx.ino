// NODO 2 - Recibe por CAN y controla dos LEDs
//   ID 0x100 -> brillo del LED 1 (PWM) segun el potenciometro
//   ID 0x101 -> LED 2 encendido/apagado segun el push button del nodo 1
// Pines: CAN TX=GPIO21, CAN RX=GPIO22, LED1=GPIO25, LED2=GPIO26 (cada uno con 220 ohm)
#include "driver/twai.h"

#define CAN_TX    GPIO_NUM_21
#define CAN_RX    GPIO_NUM_22
#define LED1_PIN  25
#define LED2_PIN  26
#define ID_POT    0x100
#define ID_BTN    0x101

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);

  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX, CAN_RX, TWAI_MODE_NORMAL);
  twai_timing_config_t  t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t  f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) == ESP_OK && twai_start() == ESP_OK) {
    Serial.println("CAN iniciado a 500 kbps, esperando mensajes...");
  } else {
    Serial.println("ERROR al iniciar CAN");
    while (true) delay(1000);
  }
}

void loop() {
  twai_message_t msg;
  if (twai_receive(&msg, pdMS_TO_TICKS(1000)) == ESP_OK) {
    if (msg.identifier == ID_POT && msg.data_length_code == 2) {
      uint16_t valor = (msg.data[0] << 8) | msg.data[1];
      analogWrite(LED1_PIN, valor >> 4);            // 0-255
    } else if (msg.identifier == ID_BTN && msg.data_length_code == 1) {
      static int anterior = -1;
      int estado = msg.data[0] ? 1 : 0;
      digitalWrite(LED2_PIN, estado);
      if (estado != anterior) {
        Serial.printf("LED2 = %s\n", estado ? "ENCENDIDO" : "APAGADO");
        anterior = estado;
      }
    }
  } else {
    Serial.println("Sin mensajes en 1 s (revisa bus / nodo 1)");
  }
}
