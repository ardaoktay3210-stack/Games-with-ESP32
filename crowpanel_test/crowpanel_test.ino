// CrowPanel 5.0 V3.0 - ekran ve GT911 testi (LVGL yok)
// GT911 ve PCA9557 ilk testte Wire ile dogrudan surulur.
#define LGFX_USE_V1
#include <Wire.h>
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
class LCD : public lgfx::LGFX_Device {
  public:
  lgfx::Bus_RGB bus;
  lgfx::Panel_RGB panel;
  LCD() {
    auto c = bus.config(); c.panel = &panel;
    c.pin_d0=8; c.pin_d1=3; c.pin_d2=46; c.pin_d3=9;
    c.pin_d4=1; c.pin_d5=5; c.pin_d6=6; c.pin_d7=7;
    c.pin_d8=15; c.pin_d9=16; c.pin_d10=4; c.pin_d11=45;
    c.pin_d12=48; c.pin_d13=47; c.pin_d14=21; c.pin_d15=14;
    c.pin_henable=40; c.pin_vsync=41; c.pin_hsync=39; c.pin_pclk=0;
    c.freq_write=12000000; c.hsync_polarity=0; c.vsync_polarity=0;
    c.hsync_front_porch=8; c.hsync_pulse_width=4; c.hsync_back_porch=43;
    c.vsync_front_porch=8; c.vsync_pulse_width=4; c.vsync_back_porch=12;
    c.pclk_active_neg=1; c.de_idle_high=0; c.pclk_idle_high=0;
    bus.config(c);
    auto p = panel.config(); p.memory_width=800; p.memory_height=480;
    p.panel_width=800; p.panel_height=480; p.offset_x=0; p.offset_y=0;
    panel.config(p); panel.setBus(&bus); setPanel(&panel);
  }
};
LCD lcd;
const uint8_t PCA = 0x41;
uint8_t gt = 0;
int oldX=-1, oldY=-1;
const uint16_t BG=0x0822, CANVAS=0x10A4, WHITE=0xFFFF, CYAN=0x07FF;
bool pcaWrite(uint8_t reg, uint8_t value) { Wire.beginTransmission(PCA); Wire.write(reg); Wire.write(value); return Wire.endTransmission()==0; }
bool pcaRead(uint8_t reg, uint8_t &value) { Wire.beginTransmission(PCA); Wire.write(reg); if (Wire.endTransmission(false)!=0) return false; if (Wire.requestFrom(PCA,(uint8_t)1)!=(uint8_t)1) return false; value=Wire.read(); return true; }
bool touchReset() { uint8_t out, mode; if (!pcaRead(1,out) || !pcaRead(3,mode)) return false; out &= 0xFC; mode &= 0xFC; if (!pcaWrite(1,out) || !pcaWrite(3,mode)) return false; delay(20); out |= 1; if (!pcaWrite(1,out)) return false; delay(100); mode |= 2; return pcaWrite(3,mode); }
bool probe(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission()==0; }
bool gtRead(uint16_t reg, uint8_t *buf, uint8_t n) { Wire.beginTransmission(gt); Wire.write((uint8_t)(reg>>8)); Wire.write((uint8_t)reg); if (Wire.endTransmission(false)!=0) return false; if (Wire.requestFrom(gt,n)!=n) return false; for (uint8_t i=0;i<n;i++) buf[i]=Wire.read(); return true; }
bool gtClear() { Wire.beginTransmission(gt); Wire.write(0x81); Wire.write(0x4E); Wire.write(0); return Wire.endTransmission()==0; }
void setup() {
  Serial.begin(115200);
  pinMode(2, OUTPUT); digitalWrite(2, LOW);
  lcd.init(); lcd.setRotation(0); lcd.fillScreen(BG);
  digitalWrite(2, HIGH);
  lcd.setTextSize(2); lcd.setTextColor(WHITE, BG);
  lcd.drawString("CrowPanel 5.0 V3 - EKRAN / DOKUNMATIK", 20, 12);
  lcd.fillRect(540, 10, 50, 24, 0xF800); lcd.fillRect(590, 10, 50, 24, 0x07E0);
  lcd.fillRect(640, 10, 50, 24, 0x001F); lcd.fillRect(690, 10, 50, 24, WHITE);
  lcd.fillRect(20, 90, 760, 370, CANVAS); lcd.drawRect(19, 89, 762, 372, WHITE);
  Wire.begin(19, 20); Wire.setClock(100000);
  bool ok = touchReset();
  if (ok && probe(0x5D)) gt=0x5D; else if (ok && probe(0x14)) gt=0x14;
  lcd.setCursor(20, 52); lcd.printf("PCA: %s   GT911: %s", ok ? "OK" : "YOK", gt ? "OK" : "YOK");
  Serial.printf("PCA reset: %s; GT911 adres: 0x%02X\n", ok ? "OK" : "HATA", gt);
}
void loop() {
  delay(12); if (!gt) return;
  uint8_t status=0; if (!gtRead(0x814E, &status, 1) || !(status & 0x80)) return;
  uint8_t n=status & 0x0F, point[8];
  if (n==0 || n>5) { gtClear(); return; }
  bool readOk = gtRead(0x814F, point, 8); gtClear(); if (!readOk) return;
  int rawX=point[1] | (point[2]<<8), rawY=point[3] | (point[4]<<8);
  int x=799-constrain(rawX,0,799), y=479-constrain(rawY,0,479);
  int px=35 + x*730/799, py=104 + y*341/479;
  if (px==oldX && py==oldY) return;
  if (oldX>=0) lcd.fillRect(oldX-9, oldY-9, 19, 19, CANVAS);
  lcd.fillCircle(px, py, 8, CYAN); oldX=px; oldY=py;
  lcd.fillRect(20, 45, 510, 30, BG); lcd.setCursor(20, 52);
  lcd.printf("X:%3d Y:%3d  HAM:%d,%d", x, y, rawX, rawY);
  Serial.printf("X:%d Y:%d  ham:%d,%d\n", x, y, rawX, rawY);
}
