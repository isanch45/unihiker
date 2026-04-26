#include <Arduino.h>
#include <WiFi.h>
#include <driver/i2s.h>
#include "unihiker_k10.h"

UNIHIKER_K10 k10;

// --- CONFIGURACIÓ WIFI I SERVIDOR ---
const char* ssid = "DIGIFIBRA-c7pA";
const char* password = "vDKfuWTJM9xL";
const char* host = "192.168.1.141"; 
const uint16_t port = 12345;

WiFiClient client;

// --- CONFIGURACIÓ MICRÒFON (16kHz Mono Real) ---
#define SAMPLE_RATE 16000
#define I2S_PORT I2S_NUM_0
#define I2S_WS 38
#define I2S_SD 39
#define I2S_SCK 0

void setup_i2s() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT, 
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 1024,
    .use_apll = false
  };

  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };

  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pin_config);
}

void pantalla(String linia1, String linia2 = "") {
  k10.setScreenBackground(0xFFFFFF);
  k10.canvas->canvasText(linia1, 10, 30, 0x000000, k10.canvas->eCNAndENFont16, 50, true);
  if(linia2 != "") {
    k10.canvas->canvasText(linia2, 10, 60, 0xFF0000, k10.canvas->eCNAndENFont16, 50, true);
  }
  k10.canvas->updateCanvas();
}

void setup() {
  Serial.begin(115200);
  k10.begin();
  k10.initScreen(2);
  k10.creatCanvas();
  
  setup_i2s();

  pantalla("Connectant WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); }
  
  pantalla("PREST PER PARLAR", "Prem Boto A");
}

void loop() {
  // ESPERAR A QUE ES PREMI EL BOTÓ A
  if (k10.buttonA->isPressed()) {
    
    if (client.connect(host, port)) {
      pantalla("GRAVANT...", "Parla ara!");
      
      const int segons = 5;
      const int mostres_reals = SAMPLE_RATE * segons;
      const int mostres_amb_fantasma = mostres_reals * 2; // Per netejar el ghosting
      
      int16_t* buffer_brut = (int16_t*) malloc(mostres_amb_fantasma * sizeof(int16_t));
      int16_t* buffer_net = (int16_t*) malloc(mostres_reals * sizeof(int16_t));

      if (buffer_brut != NULL && buffer_net != NULL) {
        size_t bytes_llegits = 0;
        
        // Llegim el bloc d'àudio
        i2s_read(I2S_PORT, buffer_brut, mostres_amb_fantasma * sizeof(int16_t), &bytes_llegits, portMAX_DELAY);

        // FILTRE ANTI-ULTRATOMBA: Saltem les mostres buides/fantasma
        for (int i = 0; i < mostres_reals; i++) {
          buffer_net[i] = buffer_brut[i * 2]; 
        }

        pantalla("ENVIANT AL PC...");
        client.write((uint8_t*)buffer_net, mostres_reals * sizeof(int16_t));
        client.print("FI_AUDIO");
        client.stop();

        free(buffer_brut);
        free(buffer_net);
        
        pantalla("PROCESSANT...", "Espera al PC");
        delay(3000); // Pausa per no repetir gravació immediata
      }
      
      pantalla("PREST PER PARLAR", "Prem Boto A");
    } else {
      pantalla("Error Servidor", "Revisa Python");
      delay(2000);
    }
  }
  delay(50); // Petit descans pel processador
} ini