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
// Satranç - 1. adım: iki oyuncu, temel yasal hamleler
// Rok ve geçerken alma yok; terfi otomatik vezir. Henüz bot veya mat/pat yok.
const int BX=24, BY=32, SQ=52;
const uint16_t LIGHT=0xCE59, DARK=0x526C, SEL=0x07FF, PANEL=0x2148;
int8_t board[8][8];
const int8_t initialBoard[8][8]={{-4,-2,-3,-5,-6,-3,-2,-4},{-1,-1,-1,-1,-1,-1,-1,-1},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0},{1,1,1,1,1,1,1,1},{4,2,3,5,6,3,2,4}};
int side=1, sx=-1, sy=-1;
bool touching=false;
int startX=-1, startY=-1, lastX=-1, lastY=-1;
int team(int p) { return (p>0)-(p<0); }
bool inside(int x,int y) { return x>=0 && x<8 && y>=0 && y<8; }
// Geometri kontrolü; attack=true sadece şah tehdidi için kullanılır.
bool geometry(int x,int y,int u,int v,bool attack) {
  int p=board[y][x], q=board[v][u], t=abs(p), dx=u-x, dy=v-y;
  if (!p || (!dx && !dy) || (q && team(q)==team(p))) return false;
  if (t==1) { int d=p>0?-1:1; if (attack) return abs(dx)==1 && dy==d; if (!dx && !q && (dy==d || (dy==2*d && y==(p>0?6:1) && !board[y+d][x]))) return true; return abs(dx)==1 && dy==d && q; }
  if (t==2) return (abs(dx)==1 && abs(dy)==2) || (abs(dx)==2 && abs(dy)==1);
  if (t==6) return abs(dx)<=1 && abs(dy)<=1;
  bool straight=(dx==0 || dy==0), diagonal=abs(dx)==abs(dy);
  if (!((t==3 && diagonal) || (t==4 && straight) || (t==5 && (straight || diagonal)))) return false;
  int stepx=(dx>0)-(dx<0), stepy=(dy>0)-(dy<0);
  for (int a=x+stepx,c=y+stepy; a!=u || c!=v; a+=stepx,c+=stepy) if (board[c][a]) return false;
  return true;
}
bool inCheck(int who) {
  int kx=-1,ky=-1; for(int y=0;y<8;y++) for(int x=0;x<8;x++) if(board[y][x]==6*who) { kx=x; ky=y; }
  if(kx<0) return true;
  for(int y=0;y<8;y++) for(int x=0;x<8;x++) if(team(board[y][x])==-who && geometry(x,y,kx,ky,true)) return true;
  return false;
}
bool legal(int x,int y,int u,int v) {
  if(!inside(x,y) || !inside(u,v) || team(board[y][x])!=side || abs(board[v][u])==6 || !geometry(x,y,u,v,false)) return false;
  int8_t p=board[y][x], q=board[v][u]; board[v][u]=p; board[y][x]=0;
  bool safe=!inCheck(side); board[y][x]=p; board[v][u]=q; return safe;
}
// Her hamlede yalnızca ilgili kareler ve durum kartı çizilir.
void square(int x,int y) { int px=BX+x*SQ, py=BY+y*SQ, p=board[y][x]; uint16_t bg=((x+y)&1)?DARK:LIGHT; lcd.fillRect(px,py,SQ,SQ,bg); if(x==sx && y==sy) { lcd.drawRect(px+1,py+1,SQ-2,SQ-2,SEL); lcd.drawRect(px+2,py+2,SQ-4,SQ-4,SEL); } if(p) { uint16_t disc=p>0?0xFFFF:0x1082, ink=p>0?0x1082:0xFFFF; lcd.fillCircle(px+26,py+26,19,disc); lcd.drawCircle(px+26,py+26,19,0x8410); char s[2]={" PAFKVS"[abs(p)],0}; lcd.setTextSize(2); lcd.setTextColor(ink,disc); lcd.drawString(s,px+20,py+18); } }
void statusCard() { lcd.fillRoundRect(470,82,300,226,16,PANEL); lcd.drawRoundRect(470,82,300,226,16,0x6DB6); lcd.setTextSize(2); lcd.setTextColor(WHITE,PANEL); lcd.drawString("SIRA",490,104); lcd.drawString(side>0?"BEYAZ":"SIYAH",490,132); lcd.setTextColor(0xFD20,PANEL); lcd.drawString(inCheck(side)?"SAH!":"",490,164); lcd.setTextColor(0xBDF7,PANEL); lcd.drawString("P Piyon  A At",490,210); lcd.drawString("F Fil    K Kale",490,236); lcd.drawString("V Vezir  S Sah",490,262); }
void paintScreen() { lcd.fillScreen(BG); lcd.setTextSize(2); lcd.setTextColor(WHITE,BG); lcd.drawString("SATRANC - ADIM 1",470,38); for(int y=0;y<8;y++) for(int x=0;x<8;x++) square(x,y); statusCard(); lcd.fillRoundRect(490,350,250,50,12,0x34D3); lcd.drawRoundRect(490,350,250,50,12,0x9F3F); lcd.setTextColor(WHITE,0x34D3); lcd.drawString("YENI OYUN",547,367); }
void resetGame() { memcpy(board,initialBoard,sizeof(board)); side=1; sx=sy=-1; paintScreen(); }
void doMove(int u,int v) { if(sx<0 || !legal(sx,sy,u,v)) return; int x=sx,y=sy; int p=board[y][x]; board[y][x]=0; board[v][u]=p; if(abs(p)==1 && (v==0 || v==7)) board[v][u]=5*team(p); sx=sy=-1; side=-side; square(x,y); square(u,v); statusCard(); }
void pressAt(int px,int py) { if(px>=490 && px<740 && py>=350 && py<400) { resetGame(); return; } if(px<BX || py<BY || px>=BX+8*SQ || py>=BY+8*SQ) return; int x=(px-BX)/SQ,y=(py-BY)/SQ; if(team(board[y][x])==side) { int ox=sx,oy=sy; sx=x; sy=y; if(ox>=0) square(ox,oy); square(x,y); } else if(sx>=0) doMove(x,y); }
void setup() { Serial.begin(115200); pinMode(2,OUTPUT); digitalWrite(2,LOW); lcd.init(); lcd.setRotation(0); digitalWrite(2,HIGH); Wire.begin(19,20); Wire.setClock(100000); bool ok=touchReset(); if(ok && probe(0x5D)) gt=0x5D; else if(ok && probe(0x14)) gt=0x14; Serial.printf("PCA reset: %s, GT911: 0x%02X\n",ok?"OK":"HATA",gt); resetGame(); }
void loop() { delay(12); if(!gt) return; uint8_t st=0; if(!gtRead(0x814E,&st,1) || !(st&0x80)) return; uint8_t n=st&0x0F, pt[8]; bool ok=true; if(n && n<=5) ok=gtRead(0x814F,pt,8); gtClear(); if(!ok || n>5) return; if(n) { int rx=pt[1] | (pt[2]<<8), ry=pt[3] | (pt[4]<<8); int px=799-constrain(rx,0,799), py=479-constrain(ry,0,479); int cx=(px>=BX && px<BX+8*SQ && py>=BY && py<BY+8*SQ)?(px-BX)/SQ:-1; int cy=cx>=0?(py-BY)/SQ:-1; if(!touching) { touching=true; startX=cx; startY=cy; pressAt(px,py); } lastX=cx; lastY=cy; } else if(touching) { touching=false; if(startX>=0 && lastX>=0 && (startX!=lastX || startY!=lastY) && sx==startX && sy==startY) doMove(lastX,lastY); } }
