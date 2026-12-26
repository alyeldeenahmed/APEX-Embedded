#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "vehicle_config.h"
#include "mt6701_core.h"
#include "mt6701_link.h"

// Encoder owns I2C0 (Wire) on GPIO10/11; matching MPU driver uses Wire1 on 8/9.
class EncoderWireBus {
public:
  bool begin(uint32_t hz) {
    started_=Wire.begin(vehicle_config::encoder_sda,vehicle_config::encoder_scl,hz);
    if(started_)Wire.setTimeOut(2);
    return started_;
  }
  void end() { if(started_)Wire.end();started_=false; }
  bool set_clock(uint32_t hz) { return started_ && Wire.setClock(hz); }
  uint8_t probe(uint8_t address) {
    Wire.beginTransmission(address);return Wire.endTransmission(true);
  }
  bool read_reg(uint8_t address,uint8_t reg,uint8_t& value,bool stop_start) {
    Wire.beginTransmission(address);
    if(Wire.write(reg)!=1) { Wire.endTransmission(true);return false; }
    if(Wire.endTransmission(stop_start)!=0)return false;
    const size_t got=Wire.requestFrom(address,size_t(1),true);
    if(got!=1 || !Wire.available()) { while(Wire.available())Wire.read();return false; }
    const int b=Wire.read();if(b<0)return false;value=uint8_t(b);return true;
  }
  bool recover() {
    end();
    const int sda=vehicle_config::encoder_sda,scl=vehicle_config::encoder_scl;
    pinMode(sda,OUTPUT_OPEN_DRAIN);digitalWrite(sda,HIGH);
    pinMode(scl,OUTPUT_OPEN_DRAIN);digitalWrite(scl,HIGH);
    if(!wait_high(scl)) { release();return false; }
    // Bus clear plus STOP; high means release, never push-pull drive high.
    for(unsigned n=0;n<9 && !digitalRead(sda);++n) {
      digitalWrite(scl,LOW);delayMicroseconds(5);digitalWrite(scl,HIGH);
      if(!wait_high(scl)) { release();return false; }
      delayMicroseconds(5);
    }
    digitalWrite(scl,LOW);digitalWrite(sda,LOW);delayMicroseconds(5);digitalWrite(scl,HIGH);
    if(!wait_high(scl)) { release();return false; }
    delayMicroseconds(5);digitalWrite(sda,HIGH);delayMicroseconds(5);
    const bool idle=digitalRead(sda)&&digitalRead(scl);release();return idle;
  }
private:
  bool started_=false;
  static bool wait_high(int pin) {
    const uint32_t start=micros();
    while(!digitalRead(pin)) { if(uint32_t(micros()-start)>1000)return false;delayMicroseconds(2); }
    return true;
  }
  static void release() {
    pinMode(vehicle_config::encoder_sda,INPUT_PULLUP);pinMode(vehicle_config::encoder_scl,INPUT_PULLUP);
  }
};
class MotorEncoder {
public:
  using Snapshot=mt6701::Snapshot;
  MotorEncoder():link_(bus_) {}
  void begin() {
    retry_at_us_=uint64_t(esp_timer_get_time())+50000;
    esp_timer_create_args_t args={};args.callback=notify;args.arg=this;
    args.name="encoder_tick";args.skip_unhandled_events=true;
    if(esp_timer_create(&args,&timer_)!=ESP_OK)return;
    if(xTaskCreatePinnedToCore(run,"motor_encoder",4096,this,4,&task_,0)!=pdPASS) { esp_timer_delete(timer_);return; }
    if(esp_timer_start_periodic(timer_,vehicle_config::encoder_poll_us)!=ESP_OK) { vTaskDelete(task_);esp_timer_delete(timer_); }
  }
  Snapshot snapshot() {
    portENTER_CRITICAL(&mux_);Snapshot value=published_;portEXIT_CRITICAL(&mux_);
    const uint64_t now=uint64_t(esp_timer_get_time());
    if(!value.acquired_us || now<value.acquired_us || now-value.acquired_us>=vehicle_config::max_sample_gap_us)value.tracking=false;
    return value;
  }
private:
  EncoderWireBus bus_;
  mt6701_link::Link<EncoderWireBus> link_;
  mt6701::AngleTracker tracker_;
  portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
  Snapshot published_;
  TaskHandle_t task_=nullptr;
  esp_timer_handle_t timer_=nullptr;
  uint64_t retry_at_us_=0;
  unsigned errors_=0;
  static void notify(void* self) { xTaskNotifyGive(static_cast<MotorEncoder*>(self)->task_); }
  static void run(void* self) {
    auto* p=static_cast<MotorEncoder*>(self);
    for(;;) { ulTaskNotifyTake(pdTRUE,portMAX_DELAY);p->poll(); }
  }
  void publish() {
    tracker_.state.address=link_.address;tracker_.state.link_state=uint8_t(link_.state);
    portENTER_CRITICAL(&mux_);published_=tracker_.state;portEXIT_CRITICAL(&mux_);
  }
  void poll() {
    const uint64_t now=uint64_t(esp_timer_get_time());if(now<retry_at_us_)return;
    if(!link_.connected) {
      if(!link_.connect(vehicle_config::encoder_bus_hz)) { tracker_.read_failed();retry_at_us_=uint64_t(esp_timer_get_time())+200000; }
      else errors_=0;
      publish();return; // Discovery is never labelled a speed acquisition.
    }
    int angle=-1;const uint64_t start=uint64_t(esp_timer_get_time());
    const bool ok=link_.sample(angle);const uint64_t end=uint64_t(esp_timer_get_time());
    if(ok) { errors_=0;tracker_.observe(angle,start,end,vehicle_config::max_sample_gap_us,vehicle_config::encoder_sign); }
    else {
      tracker_.read_failed();
      if(++errors_>=2) { link_.disconnect();tracker_.lose_continuity();errors_=0;retry_at_us_=end+20000; }
    }
    publish();
  }
};
