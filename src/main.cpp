#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <driver/i2s.h>

// --- Cấu hình WiFi ---
// Nhập Tên WiFi và Mật khẩu mạng nhà/phòng bạn vào đây
const char* ssid = "Ninh Thien";
const char* password = "13092413";

// --- Cấu hình Server Next.js ---
// Đã điền sẵn IP LAN của máy tính bạn (Nơi đang chạy trang web localhost:3000)
const char* serverUrl = "http://192.168.0.129:3000/api/hardware-audio";

// --- Cấu hình chân INMP441 (I2S) ---
#define I2S_WS 15  
#define I2S_SD 32  
#define I2S_SCK 14 

// Kích thước mảng đệm tăng lên 64000 bytes (tương đương 2 giây thu âm liên tục không ngắt quãng)
#define BUFFER_SIZE 64000
int8_t audioBuffer[BUFFER_SIZE];

void i2s_install() {
  const i2s_config_t i2s_config = {
    .mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = 16000,
    .bits_per_sample = i2s_bits_per_sample_t(16),
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT, 
    .communication_format = i2s_comm_format_t(I2S_COMM_FORMAT_STAND_I2S),
    .intr_alloc_flags = 0, 
    .dma_buf_count = 8,
    .dma_buf_len = 1024,
    .use_apll = false
  };

  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
}

void i2s_setpin() {
  const i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };

  i2s_set_pin(I2S_NUM_0, &pin_config);
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n--- Khởi động Hệ thống ---");

  // 1. Kết nối WiFi thủ công
  Serial.print("Đang kết nối WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("\nĐã kết nối WiFi thành công!");
  Serial.print("IP Address của ESP32: ");
  Serial.println(WiFi.localIP());

  // 2. Khởi tạo Micro INMP441
  Serial.println("Đang khởi tạo I2S cho Micro INMP441...");
  i2s_install();
  i2s_setpin();
  i2s_start(I2S_NUM_0);
  Serial.println("Micro đã sẵn sàng. Bắt đầu thu âm thanh và gửi về máy tính!");
}

void loop() {
  size_t bytesIn = 0;
  
  // Đọc âm thanh từ Micro
  esp_err_t result = i2s_read(I2S_NUM_0, &audioBuffer, BUFFER_SIZE, &bytesIn, portMAX_DELAY);

  if (result == ESP_OK && bytesIn > 0) {
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("Đang gửi %d bytes âm thanh về máy tính...\n", bytesIn);
      
      HTTPClient http;
      http.begin(serverUrl);
      http.addHeader("Content-Type", "application/octet-stream");
      
      // Bắn dữ liệu về localhost:3000 trên máy tính (đã được trỏ tới 192.168.0.129)
      int httpResponseCode = http.POST((uint8_t*)audioBuffer, bytesIn);
      
      if (httpResponseCode > 0) {
        Serial.printf("=> Thành công! Next.js trả về: %d\n", httpResponseCode);
      } else {
        Serial.printf("=> Lỗi gửi POST: %d (Mất kết nối tới máy tính)\n", httpResponseCode);
      }
      
      http.end();
    } else {
      Serial.println("Lỗi: Mất kết nối WiFi!");
    }
  }
  
  // KHÔNG DÙNG DELAY TẠI ĐÂY NỮA
  // I2S_read sẽ tự động block (chờ) cho đến khi thu đủ 2 giây âm thanh rồi mới đi tiếp, 
  // nên ta sẽ không bị mất chữ nào trong lúc bạn nói.
}