/*
 * HERMES — Optical Communication Prototype
 * Copyright (c) 2026 theONcompany (Oliver Batista Hansen, Nikolai Emil Tataru Kjaer & Felix Jörg Streichhahn GbR)
 * All rights reserved.
 *
 * Author: Nikolai Emil Tataru Kjaer
 * Project: https://github.com/Nikolai2008/HERMES-Optical-communication-link
 */






#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
inline uint16_t crc16(const uint8_t* p,size_t n) {
  uint16_t crc=0xffff;
  while(n--) {crc^=uint16_t(*p++)<<8;for(int b=0;b<8;b++)crc=crc&0x8000?(crc<<1)^0x1021:crc<<1;}
  return crc;
}
inline size_t makeFrame(uint8_t* f,uint8_t type,uint16_t seq,const uint8_t* payload,size_t n) {
  f[0]=0xa7;f[1]=type;f[2]=seq>>8;f[3]=seq;f[4]=n;
  if(n)memcpy(f+5,payload,n);
  uint16_t c=crc16(f,n+5);f[n+5]=c>>8;f[n+6]=c;return n+7;
}
inline bool validFrame(const uint8_t* f,size_t n) {
  return n>=7 && f[0]==0xa7 && (f[1]==1||f[1]==2) && f[4]<=24 && n==size_t(f[4])+7 &&
    crc16(f,n-2)==uint16_t((uint16_t(f[n-2])<<8)|f[n-1]);
}
class OpticalDecoder {
  uint8_t bytes[40]={};size_t bits=0;uint32_t fall=0,rise=0;
  bool active=false,firstGap=false,low=false,haveRise=false;
public:
  void reset(){bits=0;active=false;firstGap=false;low=false;haveRise=false;memset(bytes,0,sizeof bytes);}
  size_t size()const{return bits/8;}const uint8_t* data()const{return bytes;}
  bool edge(uint32_t t,bool high) {
    if(high) {
      if(!low)return false;
      uint32_t mark=t-fall;low=false;rise=t;haveRise=true;
      if(mark>=620 && mark<=1000) {bits=0;memset(bytes,0,sizeof bytes);active=true;firstGap=true;}
      else if(mark<100 || mark>500)active=false;
      return false;
    }
    uint32_t gap=t-rise;fall=t;low=true;
    if(!active || !haveRise)return false;
    if(firstGap) {firstGap=false;if(gap<1100||gap>2000)active=false;return false;}
    if(gap<180||gap>1050 || bits>=sizeof(bytes)*8) {active=false;return false;}
    bytes[bits/8]=(bytes[bits/8]<<1)|(gap>=585);bits++;
    if(bits==8 && bytes[0]!=0xa7)active=false;
    if(bits==40 && bytes[4]>24)active=false;
    if(active && bits>=56 && bits==size_t(bytes[4]+7)*8){active=false;return true;}
    return false;
  }
};
