#ifndef __xpt2046__H_
#define __xpt2046__H_

#include <Arduino.h>

#define T_CLK   25   // DCLK
#define T_CS    33   // /CS
#define T_DIN   32   // MOSI
#define T_DOUT  39   // MISO
#define T_IRQ   36   // /PENIRQ

class xpt2046
{
private:
  /* data */
  void spi_write(uint8_t data);
  uint16_t spi_read();


public:
  void touch_init();
  bool read_touch_xy(uint16_t *x, uint16_t *y);
  uint16_t read_touch_channel(uint8_t ch);  

};

void xpt2046::touch_init() {
  pinMode(T_CLK, OUTPUT);
  pinMode(T_CS, OUTPUT);
  pinMode(T_DIN, OUTPUT);
  pinMode(T_DOUT, INPUT);
  pinMode(T_IRQ, INPUT);

  digitalWrite(T_CS, HIGH);
  digitalWrite(T_CLK, LOW);
  digitalWrite(T_DIN, LOW);
}

// 傳送 8-bit 指令
void xpt2046::spi_write(uint8_t data) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(T_DIN, (data >> i) & 0x01);
    digitalWrite(T_CLK, HIGH);
    delayMicroseconds(1);
    digitalWrite(T_CLK, LOW);
    delayMicroseconds(1);
  }
}

// 讀取 16-bit 回傳值（12-bit 有效）
uint16_t xpt2046::spi_read() {
  uint16_t data = 0;
  for (int i = 0; i < 16; i++) {
    digitalWrite(T_CLK, HIGH);
    delayMicroseconds(1);
    data <<= 1;
    if (digitalRead(T_DOUT)) data++;
    digitalWrite(T_CLK, LOW);
    delayMicroseconds(1);
  }
  return data >> 4;  // 取高 12-bit
}

// 讀取 X 或 Y 軸資料（ch=0:X, ch=1:Y）
uint16_t xpt2046::read_touch_channel(uint8_t ch) {
  digitalWrite(T_CS, LOW);

  if (ch == 0)      spi_write(0b10010000); // X: CH0, 12-bit, single-end
  else if (ch == 1) spi_write(0b11010000); // Y: CH1, 12-bit, single-end

  delayMicroseconds(1);
  uint16_t value = spi_read();

  digitalWrite(T_CS, HIGH);
  return value;
}

// 取得 X, Y 座標
bool xpt2046::read_touch_xy(uint16_t *x, uint16_t *y) {
  if (digitalRead(T_IRQ) == HIGH) return false; // 未觸控（IRQ 為 LOW 時表示觸控）

  uint16_t rawX = read_touch_channel(0);
  uint16_t rawY = read_touch_channel(1);
  // *x = read_touch_channel(0);
  // *y = read_touch_channel(1);

  /*
  (120,132)  (1913,132)


  (134,1900) (1825,1911)
  */

  // tft.convertRawXY(&rawX, &rawY);

  *x = constrain(map(rawX, 120, 1825, 0, 320), 0, 320);
  *y = constrain(map(rawY, 132, 1900, 0, 240), 0, 240);

  Serial.print("【原始】X:");Serial.print(rawX);Serial.print("  Y:");Serial.println(rawY);
  Serial.print("【轉換】X:");Serial.print(*x);Serial.print("  Y:");Serial.println(*y);

  // *x = rawX;
  // *y = rawY;

  return true;
}






#endif