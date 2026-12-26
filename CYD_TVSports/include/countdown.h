#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

namespace Countdown {
constexpr int64_t MIN_UTC = 1577836800LL;  // 2020-01-01
constexpr int64_t MAX_UTC = 4102444800LL;  // 2100-01-01

inline bool leap(int y) { return y%4==0 && (y%100!=0 || y%400==0); }
inline bool dateValid(int y,int m,int d) {
  static const int md[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  return y>=1970 && y<=2100 && m>=1 && m<=12 && d>=1 &&
         d<=md[m-1]+(m==2 && leap(y));
}
inline int digits(const char* s, int n) {
  int v=0;
  for (int i=0;i<n;++i) {
    if(s[i]<'0'||s[i]>'9') return -1;
    v=v*10+s[i]-'0';
  }
  return v;
}
// Civil-day index relative to 1970-01-01, independent of DST.
inline int32_t civilDay(int y,int m,int d) {
  y -= m<=2;
  const int era=y/400, yoe=y-era*400;
  const int doy=(153*(m+(m>2?-3:9))+2)/5+d-1;
  return era*146097+yoe*365+yoe/4-yoe/100+doy-719468;
}
inline bool dateParts(const char* s,int& y,int& m,int& d) {
  if(!s || strlen(s)<10 || s[4]!='-' || s[7]!='-') return false;
  y=digits(s,4); m=digits(s+5,2); d=digits(s+8,2);
  return dateValid(y,m,d);
}
inline int32_t parseDate(const char* s) {
  int y,m,d;
  return dateParts(s,y,m,d) ? civilDay(y,m,d) : -1;
}
inline int64_t parseISO(const char* s) {
  int y,m,d;
  if(!s || strlen(s)<16 || !dateParts(s,y,m,d) ||
     (s[10]!='T' && s[10]!=' ') || s[13]!=':') return 0;
  int h=digits(s+11,2), mi=digits(s+14,2), sec=0;
  if(h<0||h>23||mi<0||mi>59) return 0;
  const char* p=s+16;
  if(*p==':') {
    if(strlen(p)<3) return 0;
    sec=digits(p+1,2); p+=3;
    if(sec<0||sec>59) return 0;
  }
  if(*p=='.') { ++p; if(*p<'0'||*p>'9') return 0; while(*p>='0'&&*p<='9') ++p; }
  int offset=0;
  if(*p=='Z' || *p=='z') { if(p[1]) return 0; }
  else if(*p=='+' || *p=='-') {
    int sign=*p=='+'?1:-1; ++p;
    const size_t n=strlen(p);
    if(n!=4 && n!=5) return 0;
    if(n==5 && p[2]!=':') return 0;
    int oh=digits(p,2), om=digits(p+(n==5?3:2),2);
    if(oh<0||oh>14||om<0||om>59||(oh==14&&om!=0)) return 0;
    offset=sign*(oh*3600+om*60);
  } else return 0; // No guessed timezone.
  return (int64_t)civilDay(y,m,d)*86400+h*3600+mi*60+sec-offset;
}
inline bool plausible(int64_t t) { return t>=MIN_UTC && t<MAX_UTC; }
inline int32_t parisDay(int64_t t) {
  time_t tt=(time_t)t; struct tm l={};
  if(!localtime_r(&tt,&l)) return -1;
  return civilDay(l.tm_year+1900,l.tm_mon+1,l.tm_mday);
}

struct Event {
  int64_t utc=0; // 0 = date only
  int32_t date=-1, endDate=-1;
  char name[48]={};
};
struct Selection {
  bool found=false, known=false;
  int64_t utc=0;
  int32_t days=0;
  char name[48]={};
};

// Choose the nearest future session. A date-only event on an earlier calendar
// day wins over a later timed event; if on the same day, prefer a known time.
// Unknown-time multi-day tournaments remain visible until their end date.
inline Selection choose(const Event* events,size_t n,int64_t now,int32_t today) {
  Selection out;
  int32_t selectedDay=INT32_MAX;
  for(size_t i=0;i<n;++i) {
    const Event& e=events[i];
    bool exact=plausible(e.utc);
    if(exact && e.utc<=now) continue;
    if(!exact && (e.date<0 || (e.endDate>=e.date?e.endDate:e.date)<today)) continue;
    int32_t day=exact?parisDay(e.utc):(e.date<today?today:e.date);
    if(day<0) continue;
    if(out.found && (day>selectedDay ||
        (day==selectedDay && out.known && (!exact || e.utc>=out.utc)))) continue;
    if(out.found && day==selectedDay && !out.known && !exact) continue;
    selectedDay=day;
    out.found=true; out.known=exact; out.utc=exact?e.utc:0;
    out.days=day-today;
    snprintf(out.name,sizeof(out.name),"%s",e.name);
  }
  return out;
}
inline int64_t remainingMinutes(const Selection& e,int64_t now) {
  return e.utc>now?(e.utc-now+59)/60:0;
}
inline int64_t daysRemaining(const Selection& e,int64_t now) {
  if(!e.found)return 0;
  return e.known?remainingMinutes(e,now)/1440:(e.days>0?e.days:0);
}
inline void tiles(const Selection& e,int64_t now,char out[7]) {
  if(!e.found){memcpy(out,"------",7);return;}
  const int64_t dayCount=daysRemaining(e,now);
  // Larger values are explicitly described under the row, rather than wrapping.
  if(dayCount>99){memcpy(out,"99----",7);return;}
  unsigned days=(unsigned)dayCount;
  if(!e.known){snprintf(out,7,"%02u----",days);return;}
  const int64_t mins=remainingMinutes(e,now);
  unsigned hours=(unsigned)(mins/60%24), minutes=(unsigned)(mins%60);
  snprintf(out,7,"%02u%02u%02u",days,hours,minutes);
}
} // namespace Countdown
