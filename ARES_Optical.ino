/*
 * HERMES — Optical Communication Prototype
 * Copyright (c) 2026 theONcompany (Oliver Batista Hansen, Nikolai Emil Tataru Kjaer & Felix Jörg Streichhahn GbR)
 * All rights reserved.
 *
 * Author: Nikolai Emil Tataru Kjaer
 * Project: https://github.com/Nikolai2008/HERMES-Optical-communication-link
 */






// ARES optical-only prototype. Arduino ESP32 core 3.3.12.
#include <Arduino.h>
#include "esp32-hal-rmt.h"
#include "decoder.h"

// Set NODE_A false for the second board. Board A is the one connected to your PC. For board B set "ARES_NODE_A 0
#ifndef ARES_NODE_A
#define ARES_NODE_A 1
#endif
constexpr bool NODE_A = ARES_NODE_A;
constexpr int TX_PIN = 3, RX_PIN = 4;
constexpr uint32_t ACK_TIMEOUT_MS = 700;
constexpr unsigned MAX_ATTEMPTS = 3;
OpticalDecoder decoder;
struct Edge { uint32_t time; bool high; };
constexpr unsigned RING_SIZE = 2048;
volatile Edge edges[RING_SIZE];
volatile unsigned head=0, tail=0;
volatile bool overflow=false, muted=false;
portMUX_TYPE edgeMux=portMUX_INITIALIZER_UNLOCKED;
uint32_t received=0, bad=0, delivered=0, failed=0;
uint16_t sequence=0, pendingSequence=0, lastSequence=0;
bool pending=false, haveLast=false, autoTest=false;
unsigned attempts=0;
uint32_t deadline=0, nextAuto=0;
uint8_t pendingFrame[40]; size_t pendingLength=0;
String input;

void ARDUINO_ISR_ATTR rxEdge() {
  portENTER_CRITICAL_ISR(&edgeMux);
  if (!muted) {
    unsigned next=(head+1)%RING_SIZE;
    if(next==tail) overflow=true;
    else { edges[head].time=micros(); edges[head].high=digitalRead(RX_PIN); head=next; }
  }
  portEXIT_CRITICAL_ISR(&edgeMux);
}
void mute(bool value) {
  portENTER_CRITICAL(&edgeMux);
  muted=value;tail=head;overflow=false;
  portEXIT_CRITICAL(&edgeMux);
  decoder.reset();
}
bool transmit(const uint8_t* frame,size_t length) {
  static rmt_data_t symbols[40*8+2];
  size_t n=0;
  auto symbol=[&](unsigned mark,unsigned gap) {
    symbols[n].level0=1;symbols[n].duration0=mark;
    symbols[n].level1=0;symbols[n].duration1=gap;n++;
  };
  symbol(780,1560); // 30 carrier cycles; gap comfortably exceeds 6 cycles.
  for(size_t i=0;i<length;i++) for(int b=7;b>=0;b--)
    symbol(260,(frame[i]&(1<<b))?780:390);
  symbol(260,3000); // Last marker makes the last data gap observable.
  mute(true);
  bool ok=rmtWrite(TX_PIN,symbols,n,1000);
  delay(8); // Receiver recovery and local optical echo suppression.
  mute(false);
  return ok;
}
void sendPending() {
  attempts++;
  if(!transmit(pendingFrame,pendingLength)) Serial.println("TX hardware failure");
  deadline=millis()+ACK_TIMEOUT_MS;
  Serial.printf("TX seq=%u attempt=%u\n",pendingSequence,attempts);
}
void sendText(const String& text) {
  if(!NODE_A) {Serial.println("Board B responds automatically; send from A.");return;}
  if(pending) {Serial.println("BUSY: waiting for acknowledgement");return;}
  if(text.length()==0 || text.length()>24) {Serial.println("Use 1..24 ASCII characters");return;}
  for(unsigned i=0;i<text.length();i++) if((uint8_t)text[i]<32 || (uint8_t)text[i]>126) {
    Serial.println("ASCII characters only");return;
  }
  pendingSequence=++sequence;
  pendingLength=makeFrame(pendingFrame,1,pendingSequence,(const uint8_t*)text.c_str(),text.length());
  pending=true;attempts=0;sendPending();
}
void onFrame(const uint8_t* f,size_t n) {
  if(!validFrame(f,n)) {bad++;Serial.println("RX CRC/format error");return;}
  uint16_t seq=(uint16_t(f[2])<<8)|f[3];
  if(NODE_A && f[1]==2 && f[4]==0 && pending && seq==pendingSequence) {
    pending=false;delivered++;Serial.printf("ACK seq=%u DELIVERED\n",seq);
  } else if(!NODE_A && f[1]==1) {
    bool duplicate=haveLast && lastSequence==seq;
    if(!duplicate) {
      received++;lastSequence=seq;haveLast=true;
      Serial.printf("RX seq=%u text=",seq);
      Serial.write(f+5,f[4]);Serial.println();
    } else Serial.printf("RX duplicate seq=%u; ACK again\n",seq);
    delay(35); // Allows A to finish transmission and reopen its receiver.
    uint8_t ack[7];size_t len=makeFrame(ack,2,seq,nullptr,0);transmit(ack,len);
  }
}
void setup() {
  pinMode(TX_PIN,OUTPUT);digitalWrite(TX_PIN,LOW);
  Serial.begin(115200);input.reserve(64);
  pinMode(RX_PIN,INPUT_PULLUP);
  if(!rmtInit(TX_PIN,RMT_TX_MODE,RMT_MEM_NUM_BLOCKS_1,1000000) ||
     // Core 3.3.12 passes carrier_level to IDF polarity_active_low.
     // false therefore modulates our HIGH marks; LOW gaps remain LED-off.
     !rmtSetCarrier(TX_PIN,true,false,38400,0.33f)) {
    while(true) {Serial.println("FATAL: RMT initialization failed");delay(1000);}
  }
  rmtSetEOT(TX_PIN,0);
  attachInterrupt(digitalPinToInterrupt(RX_PIN),rxEdge,CHANGE);
  delay(1000);
  Serial.printf("ARES OPTICAL / NODE %c / TX=3 RX=4 / 38400Hz\n",NODE_A?'A':'B');
  Serial.println("A: type text + Enter. /auto toggles 3s test; /stats shows counters.");
}
void loop() {
  bool lost;
  portENTER_CRITICAL(&edgeMux);lost=overflow;overflow=false;if(lost)tail=head;portEXIT_CRITICAL(&edgeMux);
  if(lost) {decoder.reset();bad++;Serial.println("RX edge overflow");}
  while(true) {
    Edge edge;bool available;
    portENTER_CRITICAL(&edgeMux);
    available=tail!=head;
    if(available){edge.time=edges[tail].time;edge.high=edges[tail].high;tail=(tail+1)%RING_SIZE;}
    portEXIT_CRITICAL(&edgeMux);
    if(!available)break;
    if(decoder.edge(edge.time,edge.high)) {
      uint8_t frame[40];size_t len=decoder.size();memcpy(frame,decoder.data(),len);
      decoder.reset();onFrame(frame,len);
    }
  }
  while(Serial.available()) {
    char c=Serial.read();
    if(c=='\r')continue;
    if(c=='\n') {
      if(input=="/stats")Serial.printf("received=%lu delivered=%lu failed=%lu bad=%lu\n",(unsigned long)received,(unsigned long)delivered,(unsigned long)failed,(unsigned long)bad);
      else if(input=="/auto") {autoTest=!autoTest;nextAuto=millis();Serial.println(autoTest?"AUTO ON":"AUTO OFF");}
      else sendText(input);
      input="";
    } else if(input.length()<64)input+=c;
  }
  if(pending && int32_t(millis()-deadline)>=0) {
    if(attempts<MAX_ATTEMPTS)sendPending();
    else {pending=false;failed++;Serial.printf("FAILED seq=%u (no optical ACK)\n",pendingSequence);}
  }
  if(NODE_A && autoTest && !pending && int32_t(millis()-nextAuto)>=0) {
    sendText("ARES optical test");nextAuto=millis()+3000;
  }
  delay(1);
}
