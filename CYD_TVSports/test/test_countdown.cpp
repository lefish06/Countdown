#include "../include/countdown.h"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdio>
using namespace Countdown;
int main(){
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();
  assert(parseISO("2026-12-27T13:30:00+01:00")==1798374600LL);
  assert(parseISO("2027-01-02T11:25:00+01:00")==1798885500LL);
  assert(parseISO("2027-02-14T02:00:00+01:00")==1802566800LL);
  assert(parseISO("2027-02-13T20:00:00-05:00")==1802566800LL);
  assert(parseISO("2027-03-28T03:30:00+02:00")==parseISO("2027-03-28T01:30:00Z"));
  assert(parseISO("2027-02-29T13:00Z")==0);
  assert(parseISO("2027-02-16T13:00")==0);
  assert(parseISO("2027-02-16T13:00+01:00")==parseISO("2027-02-16T12:00Z"));
  assert(parseDate("2028-02-29")==parseDate("2028-03-01")-1);
  assert(parseDate("2027-02-29")==-1);
  int64_t now=parseISO("2026-12-26T08:45:00+01:00");
  Event es[3];
  es[0].utc=parseISO("2026-12-25T18:00+01:00");
  es[1].utc=parseISO("2026-12-27T13:30+01:00");strcpy(es[1].name,"PDC");
  es[2].date=parseDate("2026-12-28");
  Selection s=choose(es,3,now,parisDay(now));
  char b[7];tiles(s,now,b);assert(!strcmp(b,"010445"));
  es[2].date=parseDate("2026-12-26");s=choose(es,3,now,parisDay(now));tiles(s,now,b);assert(!strcmp(b,"00----"));
  es[2].date=parseDate("2026-12-27");s=choose(es,3,now,parisDay(now));assert(s.known);
  es[1].utc=now-1;es[2].endDate=parseDate("2026-12-30");es[2].date=parseDate("2026-12-23");
  s=choose(es,3,now,parisDay(now));assert(s.found&&!s.known&&s.days==0);
  s=choose(es,3,parseISO("2027-01-01T00:00+01:00"),parseDate("2027-01-01"));tiles(s,now,b);assert(!strcmp(b,"------"));
  Selection a; a.found=true;a.known=true;a.utc=now+1;tiles(a,now,b);assert(!strcmp(b,"000001"));
  a.utc=now+53*86400+7*3600+4*60;tiles(a,now,b);assert(!strcmp(b,"530704"));
  a.utc=now+99LL*86400+23*3600+59*60;tiles(a,now,b);assert(!strcmp(b,"992359"));
  a.utc=now+100LL*86400;tiles(a,now,b);assert(!strcmp(b,"99----"));
  assert(daysRemaining(a,now)==100);
  a.known=false;a.days=125;tiles(a,now,b);assert(!strcmp(b,"99----"));assert(daysRemaining(a,now)==125);
  a.days=42;tiles(a,now,b);assert(!strcmp(b,"42----"));
  puts("All countdown tests passed.");
}
