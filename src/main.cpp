
/*

實現步驟:

1. AP模式設定
2. 製作網頁
3. 網頁拆分圖片檔案
4. 實現網頁分批傳送圖片
5. ESP32分批接收圖片
6. 在螢幕上顯示圖片

*/

#include <Arduino.h> 
#include <lvgl.h> 
#include <TFT_eSPI.h> 
#include <SPI.h> 
#include <ff.h> 
#include <diskio.h> 
#include <ffconf.h> 
#include <SD.h> 
#include <LittleFS.h> 
#include <WiFi.h> 
#include <AsyncTCP.h> 
#include <ESPAsyncWebServer.h>
#include <qrcode.h>

#include "xpt2046/xpt2046.h"


#define W 320
#define H 240

void startup_screen();
void toggleScreen();
void displayRawImage(const char* path);
void displayNetworkInfoWithQR();

const char *ssid = "esp32_ap";
const char *password = "123456789";

xpt2046 xpt;
TFT_eSPI tft = TFT_eSPI();
AsyncWebServer server(80);
File upload_file;


enum ScreenState {
  SHOW_IMAGE,
  SHOW_INFO
};

ScreenState currentScreen = SHOW_IMAGE;


void setup() {
  Serial.begin(115200);

  // 啟動 SPIFFS
  if(!SPIFFS.begin(true)){
    Serial.println("SPIFFS mount failed");
    return;
  }

  // TFT 初始化
  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  xpt.touch_init();

  startup_screen();
  delay(5000);

  // 如果開機時 SPIFFS 有圖片，就顯示
  if(SPIFFS.exists("/uploaded.raw"))
  {
    Serial.println("找到已上傳圖片，開始顯示...");
  }
  else 
  {
    Serial.println("沒有圖片可以顯示");
  }

  // 啟動 AP
  WiFi.mode(WIFI_MODE_AP);
  WiFi.softAP(ssid, password);
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  // 提供首頁
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    if(SPIFFS.exists("/index.html")){
      request->send(SPIFFS, "/index.html", "text/html");
    } else {
      request->send(404, "text/plain", "index.html not found");
    }
  });

  // 上傳 RGB565 二進位檔
  server.on("/upload", HTTP_POST,
    [](AsyncWebServerRequest *request){
      request->send(200, "text/plain", "ok");
    },
    [](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final){
      if(index == 0){
        upload_file = SPIFFS.open("/uploaded.raw", FILE_WRITE);
        if(!upload_file){
          Serial.println("開啟檔案失敗！");
          return;
        }
        Serial.println("開始接收圖片...");
      }

      if(upload_file){
        upload_file.write(data, len);
        Serial.printf("接收 chunk: %u bytes, index=%u\n", (unsigned int)len, (unsigned int)index);
      }

      if(final){
        upload_file.close();
        Serial.println("圖片接收完成！");
        displayRawImage("/uploaded.raw");
      }
    }
  );

  // 提供已上傳的圖片預覽
  server.on("/uploaded.raw", HTTP_GET, [](AsyncWebServerRequest *request){
    if(SPIFFS.exists("/uploaded.raw")){
      request->send(SPIFFS, "/uploaded.raw", "application/octet-stream");
    } else {
      request->send(404, "text/plain", "uploaded.raw not found");
    }
  });

  server.begin();
  Serial.println("Server started");
}

void loop() 
{
  uint16_t x, y;
  if (xpt.read_touch_xy(&x, &y)) {  // 如果觸控到螢幕
    delay(20);
    if (xpt.read_touch_xy(&x, &y)){
      toggleScreen();
    }
    while(xpt.read_touch_xy(&x, &y));      
  }
}

// 顯示 RGB565 二進位檔
void displayRawImage(const char* path)
{
  File f = SPIFFS.open(path, FILE_READ);
  if(!f){
    Serial.println("檔案不存在！");
    return;
  }

  if(f.size() != W*H*2){
    Serial.println("檔案大小錯誤！");
    f.close();
    return;
  }

  uint16_t line[W];
  for(int y=0; y<H; y++){
    f.read((uint8_t*)line, W*2);
    tft.pushImage(0, y, W, 1, line);
  }

  f.close();
  Serial.println("圖片顯示完成！");
}

void toggleScreen() 
{
  if(currentScreen == SHOW_IMAGE){
    // 顯示網路資訊
    displayNetworkInfoWithQR();

    currentScreen = SHOW_INFO;
  } else {
    // 顯示圖片
    displayRawImage("/uploaded.raw");
    currentScreen = SHOW_IMAGE;
  }
}


void startup_screen()
{
  String str[3] = {"Loading.", "Loading..", "Loading..."};

  uint8_t i= 0;
  uint32_t time = millis();

  
  while(millis() - time <= 3000)
  {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE);
    tft.setTextSize(4);
    tft.setCursor(50, 100);
    tft.printf("%s", str[i]);
    if(i >= 2) i=0;
    else i++;
    delay(300);
  }

  currentScreen = SHOW_INFO;
  toggleScreen();
}


void displayNetworkInfoWithQR() 
{
    tft.fillScreen(TFT_WHITE);

    // 上方文字資訊
    tft.setTextColor(TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(10, 15);
    tft.printf("SSID: %s", ssid);
    tft.setCursor(10, 35);
    tft.printf("PWD:  %s", password);
    tft.setCursor(10, 55);
    tft.printf("IP:   %s", WiFi.softAPIP().toString().c_str());

    tft.setCursor(60, 215);
    tft.printf("WiFi");
    tft.setCursor(220, 215);
    tft.printf("HTML");

    // 下方左右 QR Code
    int qrScale = 4;
    int qrY = 90;          // QR Code Y 起點
    int qrLeftX = 25;       // 左側 QR Code X
    int qrRightX = 180;     // 右側 QR Code X

    // 1. 左側：WiFi QR Code (自動連線)
    QRCode wifiQR;
    uint8_t wifiBuf[qrcode_getBufferSize(3)];
    String wifiStr = "WIFI:T:WPA;S:" + String(ssid) + ";P:" + String(password) + ";;";
    qrcode_initText(&wifiQR, wifiBuf, 3, 0, wifiStr.c_str());

    for(int y=0; y<wifiQR.size; y++){
        for(int x=0; x<wifiQR.size; x++){
            if(qrcode_getModule(&wifiQR,x,y)){
                tft.fillRect(qrLeftX + x*qrScale, qrY + y*qrScale, qrScale, qrScale, TFT_BLACK);
            }
        }
    }

    // 2. 右側：網頁 QR Code
    QRCode webQR;
    uint8_t webBuf[qrcode_getBufferSize(3)];
    String webStr = "http://" + WiFi.softAPIP().toString(); // 或你的首頁路徑
    qrcode_initText(&webQR, webBuf, 3, 0, webStr.c_str());

    for(int y=0; y<webQR.size; y++){
        for(int x=0; x<webQR.size; x++){
            if(qrcode_getModule(&webQR,x,y)){
                tft.fillRect(qrRightX + x*qrScale, qrY + y*qrScale, qrScale, qrScale, TFT_BLACK);
            }
        }
    }
}
