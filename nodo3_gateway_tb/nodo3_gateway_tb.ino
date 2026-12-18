// NODO 3 - Gateway: recibe por CAN y publica en ThingsBoard por MQTT
//   ID 0x100 -> potenciometro   ID 0x101 -> LED 2 (boton)   ID 0x102 -> temperatura y humedad
// Pines: CAN TX = GPIO21, CAN RX = GPIO22
// Libreria necesaria: "PubSubClient" de Nick O'Leary
#include <WiFi.h>
#include <PubSubClient.h>
#include "driver/twai.h"

// ======= DATOS DE CONEXION =======
const char* WIFI_SSID = "TU_RED_WIFI_2.4GHz";
const char* WIFI_PASS = "TU_CONTRASENA";
const char* TB_TOKEN  = "TU_ACCESS_TOKEN";        // Access token del dispositivo en ThingsBoard
const char* TB_HOST   = "mqtt.thingsboard.cloud"; // ThingsBoard Cloud
const int   TB_PORT   = 1883;
// =================================

#define CAN_TX  GPIO_NUM_21
#define CAN_RX  GPIO_NUM_22
#define ID_POT  0x100
#define ID_BTN  0x101
#define ID_TEMP 0x102

WiFiClient   wifiClient;
PubSubClient mqtt(wifiClient);

int   pot = -1;        // ultimo valor del potenciometro
int   led2 = 0;        // estado del LED 2 (boton)
float temperatura = NAN;
int   humedad = -1;
unsigned long tUltimoEnvio = 0;

void conectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.print("Conectando a Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.print("\nWi-Fi OK, IP: "); Serial.println(WiFi.localIP());
}

void conectarMQTT() {
  while (!mqtt.connected()) {
    Serial.print("Conectando a ThingsBoard... ");
    if (mqtt.connect("nodo3_esp32", TB_TOKEN, NULL)) {
      Serial.println("OK");
    } else {
      Serial.printf("fallo (rc=%d), reintento en 3 s\n", mqtt.state());
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX, CAN_RX, TWAI_MODE_NORMAL);
  twai_timing_config_t  t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t  f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g, &t, &f) == ESP_OK && twai_start() == ESP_OK) {
    Serial.println("CAN iniciado a 500 kbps");
  } else {
    Serial.println("ERROR al iniciar CAN");
    while (true) delay(1000);
  }

  conectarWiFi();
  mqtt.setServer(TB_HOST, TB_PORT);
  conectarMQTT();
}

void loop() {
  // 1) Leer todos los mensajes CAN pendientes sin bloquear
  twai_message_t msg;
  while (twai_receive(&msg, 0) == ESP_OK) {
    if (msg.identifier == ID_POT && msg.data_length_code == 2) {
      pot = (msg.data[0] << 8) | msg.data[1];
    } else if (msg.identifier == ID_BTN && msg.data_length_code == 1) {
      led2 = msg.data[0] ? 1 : 0;
    } else if (msg.identifier == ID_TEMP && msg.data_length_code == 3) {
      int16_t t10 = (int16_t)((msg.data[0] << 8) | msg.data[1]);
      temperatura = t10 / 10.0;
      humedad = msg.data[2];
    }
  }

  // 2) Mantener Wi-Fi y MQTT conectados
  if (WiFi.status() != WL_CONNECTED) conectarWiFi();
  if (!mqtt.connected()) conectarMQTT();
  mqtt.loop();

  // 3) Publicar cada 1 segundo
  if (millis() - tUltimoEnvio >= 1000 && pot >= 0) {
    tUltimoEnvio = millis();
    char json[128];
    if (isnan(temperatura)) {
      snprintf(json, sizeof(json), "{\"pot\":%d,\"brillo\":%d,\"led2\":%d}",
               pot, pot >> 4, led2);
    } else {
      snprintf(json, sizeof(json),
               "{\"pot\":%d,\"brillo\":%d,\"led2\":%d,\"temperatura\":%.1f,\"humedad\":%d}",
               pot, pot >> 4, led2, temperatura, humedad);
    }
    if (mqtt.publish("v1/devices/me/telemetry", json)) {
      Serial.print("Publicado: "); Serial.println(json);
    } else {
      Serial.println("Error al publicar");
    }
  }
}
