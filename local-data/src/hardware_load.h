#pragma once
#include <Arduino.h>
#include <esp_freertos_hooks.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "load_math.h"

// Task occupancy sampled by the system tick. No extra task, busy-loop
// calibration, or delay is needed. ISR time between samples is not profiled.
namespace HardwareLoad {
static portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t ticks[portNUM_PROCESSORS]={};
static volatile uint32_t idle[portNUM_PROCESSORS]={};
static TaskHandle_t idleTasks[portNUM_PROCESSORS]={};
static uint32_t previousTicks[portNUM_PROCESSORS]={}, previousIdle[portNUM_PROCESSORS]={};
static uint32_t previousMs=0, previousQueries=0;
static bool enabled=false;
static float usage=NAN, qps=0;
static uint32_t sampleMs=0;

static void IRAM_ATTR sampleCore(unsigned core) {
  const bool isIdle=xTaskGetCurrentTaskHandleForCPU(core)==idleTasks[core];
  portENTER_CRITICAL_ISR(&mux);
  ++ticks[core];
  if (isIdle) ++idle[core];
  portEXIT_CRITICAL_ISR(&mux);
}
static void IRAM_ATTR tick0() { sampleCore(0); }
#if portNUM_PROCESSORS > 1
static void IRAM_ATTR tick1() { sampleCore(1); }
#endif
static bool begin(uint32_t queries) {
  for (unsigned i=0; i<portNUM_PROCESSORS; ++i) idleTasks[i]=xTaskGetIdleTaskHandleForCPU(i);
  enabled=esp_register_freertos_tick_hook_for_cpu(tick0,0)==ESP_OK;
#if portNUM_PROCESSORS > 1
  if (enabled && esp_register_freertos_tick_hook_for_cpu(tick1,1)!=ESP_OK) {
    esp_deregister_freertos_tick_hook_for_cpu(tick0,0); enabled=false;
  }
#endif
  previousMs=millis(); previousQueries=queries;
  return enabled;
}
static void update(uint32_t queries) {
  uint32_t now=millis(), elapsed=now-previousMs;
  if (elapsed<1000) return;
  uint32_t currentTicks[portNUM_PROCESSORS], currentIdle[portNUM_PROCESSORS];
  portENTER_CRITICAL(&mux);
  for (unsigned i=0; i<portNUM_PROCESSORS; ++i) { currentTicks[i]=ticks[i]; currentIdle[i]=idle[i]; }
  portEXIT_CRITICAL(&mux);
  uint32_t total=0, idleTotal=0;
  for (unsigned i=0; i<portNUM_PROCESSORS; ++i) {
    total+=currentTicks[i]-previousTicks[i]; idleTotal+=currentIdle[i]-previousIdle[i];
    previousTicks[i]=currentTicks[i]; previousIdle[i]=currentIdle[i];
  }
  usage=enabled && total ? LoadMath::cpu(total,idleTotal) : NAN;
  qps=LoadMath::rate(previousQueries,queries,elapsed);
  sampleMs=elapsed; previousMs=now; previousQueries=queries;
}
}
