#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <LovyanGFX.hpp>
#include "settings.h"
#include "display.h"
#include "countdown.h"
#include "root_cas.h"

using Countdown::Event;
using Countdown::Selection;
static CYDDisplay lcd;
static lgfx::LGFX_Sprite tile(&lcd);
static constexpr unsigned SPORTS=3, MAX_EVENTS=128;
static const char* labels[SPORTS]={"DARTS","BIATHLON","NASCAR"};
static const char* urls[SPORTS]={
  "https://raw.githubusercontent.com/lefish06/Countdown/main/darts_tv_2027.json",
  "https://raw.githubusercontent.com/lefish06/Countdown/main/Biathlon",
  "https://raw.githubusercontent.com/lefish06/Countdown/main/nascar_tv_2027.json"
};
struct Calendar {
  Event events[MAX_EVENTS];
  size_t count=0;
  bool loaded=false, lastOk=false;
};
static Calendar calendars[SPORTS];
static SemaphoreHandle_t lock;
static uint32_t lastRefresh=0;
static bool workerStarted=false, refreshBusy=false;
static bool lastNetworkOK=false;

static constexpr uint16_t BG=0x0841, ROW=0x10A3, TOP=0x2965, BOTTOM=0x18C3,
    EDGE=0x4A49, WHITE=0xF7BE, MUTED=0x9D15, SHADOW=0x0000;
static const uint16_t accents[]={0xFDE0,0x6E9F,0xFB2B};
static constexpr int TILE_COUNT=6;
// Three 52-pixel pairs, separated by 22-pixel gaps.
static const int X[TILE_COUNT]={110,137,184,211,258,285};
static constexpr int H=38,W=25,HINGE=19;
static int rowY(int r) {return 28+66*r;}
static int tileY(int r){return rowY(r)+13;}
static const uint8_t digit[11][7]={
  {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
  {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
  {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
  {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
  {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14},
  {0,0,0,31,0,0,0}
};
struct TileState {char shown='-',target='-';uint32_t starts=0;bool moving=false;};
static TileState states[SPORTS][TILE_COUNT];
static char rowDescriptions[SPORTS][51] = {};
static char footerLast[51]={}, clockLast[12]={};

static void textAt(int x,int y,const char* s,uint16_t c,uint16_t bg,uint8_t size=1) {
  lcd.setTextSize(size); lcd.setTextColor(c,bg); lcd.setCursor(x,y); lcd.print(s);
}
// Draw a half-face compressed toward the hinge. The number itself is rasterized
// into the moving surface (not simply replaced at the midpoint).
static void face(char c,bool top,int shownHeight,uint16_t color) {
  if(shownHeight<=0) return;
  const int full=18, start=top?HINGE-shownHeight:HINGE+1;
  int glyph=c>='0'&&c<='9'?c-'0':10;
  for(int row=0;row<shownHeight;++row){
    int y=start+row;
    int src=(top?1:20)+(row*full/shownHeight);
    tile.drawFastHLine(2,y,W-4,color);
    if(src>=5 && src<33){
      const uint8_t mask=digit[glyph][(src-5)/4];
      for(int col=0;col<5;++col)
        if(mask&(1<<(4-col))) tile.drawFastHLine(3+4*col,y,4,WHITE);
    }
  }
}
static void renderTile(int r,int c,char oldChar,char nextChar,unsigned frame) {
  tile.fillScreen(ROW);
  tile.fillRoundRect(0,0,W,H,3,SHADOW);
  tile.drawRoundRect(0,0,W,H,3,EDGE);
  if(frame>=12) {
    face(nextChar,true,18,TOP);face(nextChar,false,18,BOTTOM);
  } else {
    face(nextChar,true,18,TOP);face(oldChar,false,18,BOTTOM);
    if(frame<6) face(oldChar,true,18-(frame*18/6),TOP);
    else face(nextChar,false,(frame-5)*18/6,BOTTOM);
  }
  tile.drawFastHLine(1,HINGE,W-2,SHADOW);
  tile.drawPixel(1,HINGE-1,MUTED);tile.drawPixel(W-2,HINGE-1,MUTED);
  tile.pushSprite(X[c],tileY(r));
}
static void setTiles(int r,const char* next,uint32_t now) {
  for(int c=0;c<TILE_COUNT;++c){
    TileState& s=states[r][c];
    if(next[c]==s.target) continue;
    if(s.moving) s.shown=s.target;
    s.target=next[c];s.starts=now+18*c;s.moving=true;
  }
}
static void animate(uint32_t now) {
  for(int r=0;r<3;++r) for(int c=0;c<TILE_COUNT;++c) {
    TileState& s=states[r][c];if(!s.moving || (int32_t)(now-s.starts)<0) continue;
    unsigned f=(now-s.starts)/28;
    renderTile(r,c,s.shown,s.target,f);
    if(f>=12){s.shown=s.target;s.moving=false;}
  }
}
static void setDescription(int r,const char* desc) {
  if(!strncmp(rowDescriptions[r],desc,sizeof(rowDescriptions[r])-1))return;
  snprintf(rowDescriptions[r],sizeof(rowDescriptions[r]),"%s",desc);
  lcd.fillRect(10,rowY(r)+54,300,9,ROW);
  textAt(10,rowY(r)+54,rowDescriptions[r],MUTED,ROW);
}
static void layout() {
  lcd.fillScreen(BG);textAt(8,4,"TVSPORTS",WHITE,BG,2);
  for(int r=0;r<3;++r){
    int y=rowY(r);
    lcd.fillRoundRect(4,y,312,64,5,ROW);
    lcd.fillRect(4,y+9,3,40,accents[r]);
    textAt(10,y+24,labels[r],accents[r],ROW,2);
    textAt(121,y+3,"JOURS",MUTED,ROW);
    textAt(207,y+3,"H",MUTED,ROW);
    textAt(275,y+3,"MIN",MUTED,ROW);
    for(int c=0;c<TILE_COUNT;++c)renderTile(r,c,'-','-',12);
    setDescription(r,"En attente du calendrier...");
  }
}
static void footer(const char* label) {
  if(!strncmp(label,footerLast,sizeof(footerLast)-1))return;
  snprintf(footerLast,sizeof(footerLast),"%s",label);
  lcd.fillRect(0,226,320,14,BG);
  textAt(8,230,footerLast,MUTED,BG);
}
static void headerClock(int64_t now,bool valid) {
  char b[12]="--:--";
  if(valid){time_t t=(time_t)now;struct tm tm={};localtime_r(&t,&tm);snprintf(b,sizeof(b),"%02d:%02d",tm.tm_hour,tm.tm_min);}
  if(strcmp(clockLast,b)){
    snprintf(clockLast,sizeof(clockLast),"%s",b);
    lcd.fillRect(248,4,70,20,BG);
    textAt(250,4,b,MUTED,BG,2);
  }
}
// Connection light beside the clock; paint only when the status changes.
static void connectionDot(uint32_t ms,bool clockValid,bool dataOK,bool downloading) {
  constexpr uint16_t RED=0xF800, YELLOW=0xFFE0, GREEN=0x07E0;
  static uint16_t lastColor=0;
  static bool searching=false;
  static uint32_t searchStarted=0;
  uint16_t color=RED;
  if(!TVSPORTS_DEMO && *WIFI_SSID && workerStarted) {
    if(WiFi.status()==WL_CONNECTED) {
      searching=false;
      color=clockValid && dataOK && !downloading ? GREEN : YELLOW;
    } else {
      if(!searching){searching=true;searchStarted=ms;}
      color=(ms-searchStarted<20000UL)?YELLOW:RED;
    }
  }
  if(color==lastColor)return;
  lastColor=color;
  lcd.fillCircle(235,12,5,color);
}
// Compact Latin UTF-8 titles for the small built-in bitmap font.
static void asciiName(char* dest,size_t size,const char* src) {
  size_t j=0;
  if(!src)src="Evenement";
  for(size_t i=0;src[i] && j+1<size;){
    unsigned char c=src[i++];
    if(c<128) { if(c>=32) dest[j++]=(char)c; }
    else if(c==0xc3 && src[i]){
      unsigned char x=src[i++];
      char a=x>=0x80 && x<=0x85?'A':x==0x87?'C':x>=0x88&&x<=0x8b?'E':
        x>=0x8c&&x<=0x8f?'I':x>=0x92&&x<=0x96?'O':x>=0x99&&x<=0x9c?'U':
        x>=0xa0&&x<=0xa5?'a':x==0xa7?'c':x>=0xa8&&x<=0xab?'e':
        x>=0xac&&x<=0xaf?'i':x>=0xb2&&x<=0xb6?'o':x>=0xb9&&x<=0xbc?'u':'?';
      dest[j++]=a;
    } else {
      while((unsigned char)src[i]>=0x80 && (unsigned char)src[i]<0xc0)++i;
      dest[j++]=' ';
    }
  }
  dest[j]='\0';
}
static bool fetchSport(unsigned sport) {
  // Public HTTPS JSON: verified TLS, no tokens or credentials sent to GitHub.
  WiFiClientSecure client;client.setCACert(GITHUB_ROOT_CAS);
  client.setHandshakeTimeout(15);
  HTTPClient http;http.useHTTP10(true);http.setConnectTimeout(8000);http.setTimeout(8000);
  if(!http.begin(client,urls[sport])) return false;
  http.addHeader("Accept-Encoding","identity");
  const int code=http.GET();
  if(code!=HTTP_CODE_OK){Serial.printf("%s HTTP %d\n",labels[sport],code);http.end();return false;}
  JsonDocument filter;
  JsonObject f=filter["events"][0].to<JsonObject>();
  f["name"]=true; f["short_name"]=true; f["date"]=true; f["end_date"]=true;
  f["start_local"]=true; f["utc"]=true; f["status"]=true;
  JsonDocument data;
  auto err=deserializeJson(data,http.getStream(),DeserializationOption::Filter(filter));
  http.end();
  if(err || !data["events"].is<JsonArray>()){
    Serial.printf("%s JSON: %s\n",labels[sport],err.c_str());return false;
  }
  JsonArray a=data["events"].as<JsonArray>();
  if(a.size()>MAX_EVENTS){
    Serial.printf("%s too many events (%u)\n",labels[sport],(unsigned)a.size());return false;
  }
  static Event tmp[MAX_EVENTS];
  size_t k=0;
  for(JsonObject v:a){
    const char* status=v["status"]|"";
    if(!strcmp(status,"cancelled")||!strcmp(status,"canceled")||!strcmp(status,"postponed"))continue;
    Event e;
    e.date=Countdown::parseDate(v["date"].as<const char*>());
    e.endDate=Countdown::parseDate(v["end_date"].as<const char*>());
    if(e.endDate<e.date)e.endDate=e.date;
    int64_t parsed=Countdown::parseISO(v["start_local"].as<const char*>());
    if(Countdown::plausible(parsed))e.utc=parsed;
    else if(v["start_local"].isNull() && strcmp(status,"time_tbc") && strcmp(status,"date_tbc")){
      int64_t u=v["utc"]|0LL;if(Countdown::plausible(u))e.utc=u;
    }
    if(!e.utc&&e.date<0)continue;
    const char* name=v["short_name"]|"";if(!*name)name=v["name"]|"Evenement";
    asciiName(e.name,sizeof(e.name),name);
    tmp[k++]=e;
  }
  // An empty valid JSON is allowed; an entirely malformed populated calendar is not.
  if(a.size()>0 && k==0){Serial.printf("%s calendrier sans date valide\n",labels[sport]);return false;}
  xSemaphoreTake(lock,portMAX_DELAY);
  memcpy(calendars[sport].events,tmp,k*sizeof(Event));
  calendars[sport].count=k;calendars[sport].loaded=true;
  xSemaphoreGive(lock);
  Serial.printf("%s: %u evenements\n",labels[sport],(unsigned)k);
  return true;
}
static void networkTask(void*) {
  // Wait for Wi-Fi and NTP: the ESP32 must know the date for TLS and countdowns.
  for(;;){
    if(!*WIFI_SSID){vTaskDelay(pdMS_TO_TICKS(10000));continue;}
    if(WiFi.status()!=WL_CONNECTED || !Countdown::plausible(time(nullptr))){
      vTaskDelay(pdMS_TO_TICKS(1000));continue;
    }
    xSemaphoreTake(lock,portMAX_DELAY);refreshBusy=true;xSemaphoreGive(lock);
    bool ok=true;
    for(unsigned i=0;i<SPORTS;++i){
      bool current=fetchSport(i);
      xSemaphoreTake(lock,portMAX_DELAY);calendars[i].lastOk=current;xSemaphoreGive(lock);
      ok &= current;
    }
    xSemaphoreTake(lock,portMAX_DELAY);
    lastNetworkOK=ok; refreshBusy=false;if(ok)lastRefresh=millis();
    xSemaphoreGive(lock);
    const uint32_t wait=ok?DATA_REFRESH_MS:RETRY_MS;
    uint32_t start=millis();
    while(millis()-start<wait && WiFi.status()==WL_CONNECTED)vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
static int64_t demoBase=0;
static int64_t demoNow(){
  if(!demoBase)demoBase=1798286400LL;
  return demoBase+millis()/100; // 10x time: 1 minute in 6 seconds.
}
static void refreshScreen(uint32_t ms) {
  int64_t now=TVSPORTS_DEMO?demoNow():time(nullptr);
  bool valid=Countdown::plausible(now);
  headerClock(now,valid);
  Selection picks[3];bool loaded[3]={};bool ok=true,busy=false;uint32_t fetched=0;
  if(TVSPORTS_DEMO){
    const char* names[]={"PDC WM - DEMO","Pokljuka - DEMO","Daytona - DEMO"};
    const int64_t deltas[]={1*86400+4*3600+45*60,6*86400+12*3600+8*60,53*86400+7*3600+4*60};
    for(int r=0;r<3;r++){
      picks[r].found=picks[r].known=loaded[r]=true;picks[r].utc=demoBase+deltas[r];
      snprintf(picks[r].name,sizeof(picks[r].name),"%s",names[r]);
    }
  } else {
    xSemaphoreTake(lock,portMAX_DELAY);
    ok=lastNetworkOK;busy=refreshBusy;fetched=lastRefresh;
    int32_t today=valid?Countdown::parisDay(now):-1;
    for(int r=0;r<3;++r){
      loaded[r]=calendars[r].loaded;
      if(valid && loaded[r])picks[r]=Countdown::choose(calendars[r].events,calendars[r].count,now,today);
    }
    xSemaphoreGive(lock);
  }
  for(int r=0;r<3;r++){
    char t[TILE_COUNT+1];Countdown::tiles(picks[r],now,t);setTiles(r,t,ms);
    char desc[51];
    if(!valid)snprintf(desc,sizeof(desc),"Synchronisation de l'heure...");
    else if(!loaded[r])snprintf(desc,sizeof(desc),"Calendrier en attente");
    else if(!picks[r].found)snprintf(desc,sizeof(desc),"Aucun prochain evenement");
    else if(Countdown::daysRemaining(picks[r],now)>99)snprintf(desc,sizeof(desc),"%ld JOURS | %.32s",(long)Countdown::daysRemaining(picks[r],now),picks[r].name);
    else if(picks[r].known)snprintf(desc,sizeof(desc),"%.49s",picks[r].name);
    else if(picks[r].days==0)snprintf(desc,sizeof(desc),"%.25s | AUJ. HEURE TBC",picks[r].name);
    else snprintf(desc,sizeof(desc),"%.26s | HEURE A CONF.",picks[r].name);
    setDescription(r,desc);
  }
  connectionDot(ms,valid,ok,busy);
  if(TVSPORTS_DEMO)footer("DEMO 10x  |  Donnees fictives");
  else if(!*WIFI_SSID)footer("Configurer include/secrets.h");
  else if(!workerStarted)footer("Erreur: redemarrer le CYD");
  else if(WiFi.status()!=WL_CONNECTED)footer("Wi-Fi hors ligne | cache RAM");
  else if(!valid)footer("Wi-Fi OK | attente NTP");
  else if(busy)footer("Mise a jour GitHub...");
  else if(!ok)footer("GitHub: erreur | cache RAM");
  else {char status[51];snprintf(status,sizeof(status),"GitHub OK | MAJ il y a %lu min",(unsigned long)((ms-fetched)/60000));footer(status);}
}
void setup(){
  Serial.begin(115200);
  setenv("TZ",PARIS_TZ,1);tzset();
  lcd.init();lcd.setRotation(SCREEN_ROTATION);lcd.setBrightness(SCREEN_BRIGHTNESS);
  tile.setColorDepth(16);
  if(!tile.createSprite(W,H)){Serial.println("Erreur allocation sprite");while(true)delay(1000);}
  layout();
  lock=xSemaphoreCreateMutex();
  if(!lock){footer("Erreur memoire");while(true)delay(1000);}
#if !TVSPORTS_DEMO
  if(*WIFI_SSID){
    WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
    configTzTime(PARIS_TZ,"pool.ntp.org","time.nist.gov");
    workerStarted=xTaskCreatePinnedToCore(networkTask,"github",12288,nullptr,1,nullptr,0)==pdPASS;
  }
#endif
}
void loop(){
  static uint32_t lastPoll=0;static bool first=true;
  const uint32_t ms=millis();
  if(first||ms-lastPoll>=250){first=false;lastPoll=ms;refreshScreen(ms);}
  animate(ms);
  delay(25);
}
