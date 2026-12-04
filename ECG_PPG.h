#pragma once

#include <Arduino.h>
#include <MAX30105.h>
#include <Protocentral_ADS1292R.h>
#include "config.h"

// i made ads1292 the timing master, its drdy triggers ecg and collects the corresponding ppg sample of the same timestamp
struct SynchronizedSample
{
  int32_t ecg;
  uint32_t ir;
  uint32_t sampleNumber;
};

SynchronizedSample outputBuffer[BUFFER_SIZE];
uint8_t outputIndex = 0;

struct IRSample
{
  uint32_t ir;
  uint32_t timestamp;
};
IRSample irHistory[IR_HISTORY_SIZE];

int32_t ecgFillter(int32_t input)
{
  int32_t output = input; // for now, filter will be determined by/after the test samples

  return output;
}

void storeIR(uint32_t ir, uint32_t timestamp)
{
  irHistory[irWriteIndex].ir = ir;
  irHistory[irWriteIndex].timestamp = timestamp;

  irWriteIndex = (irWriteIndex + 1) % IR_HISTORY_SIZE;

  if (irCount < IR_HISTORY_SIZE)
  {
    irCount++;
  }
}

bool getIRAtTime(uint32_t targetTime, uint32_t &result)
{

  if (irCount < 2)
  {
    return false;
  }

  int oldest = (irWriteIndex - irCount + IR_HISTORY_SIZE) % IR_HISTORY_SIZE;

  for (int i = 0; i < irCount - 1; i++)
  {

    int index1 = (oldest + i) % IR_HISTORY_SIZE;
    int index2 = (oldest + i + 1) % IR_HISTORY_SIZE;

    IRSample a = irHistory[index1];
    IRSample b = irHistory[index2];

    if ((int32_t)(targetTime - a.timestamp) >= 0 &&
        (int32_t)(b.timestamp - targetTime) >= 0)
    {

      uint32_t interval = b.timestamp - a.timestamp;

      if (interval == 0)
      {
        result = a.ir;
        return true;
      }

      uint32_t elapsed = targetTime - a.timestamp;

      int64_t difference = (int64_t)b.ir - (int64_t)a.ir;

      result = a.ir +
               (difference * elapsed) / interval;

      return true;
    }
  }

  return false;
}

void transferBuffer()
{
  if (outputIndex < BUFFER_SIZE)
    return;
  // Packet header
  txPacket.magic = 0x4354;
  txPacket.version = 1;
  txPacket.packetNumber = packetCounter++;

  txPacket.HEARTRATE = heartRate;
  txPacket.SPO2 = spo2;

  // Flags indicate whether valid values have been calculated
  txPacket.flags = 0;

  if (validHR)
    txPacket.flags |= (1 << 0);

  if (validSpO2)
    txPacket.flags |= (1 << 1);

  for (uint8_t i = 0; i < BUFFER_SIZE; i++)
  {
    txPacket.ECG[i] = outputBuffer[i].ecg;
    txPacket.PPG[i] = outputBuffer[i].ir;
  }

  outputIndex = 0;
  packetReady = true;
}

void readEcg()
{
  bool ready;
  uint32_t timestamp;
  noInterrupts();
  ready = adsReady;
  timestamp = adsReadyTime;
  adsReady = false;
  interrupts();
  if (!ready)
  {
    return;
  }
  ADS1292R_Sample sample;
  if (ads.available() && ads.read(sample))
  {
    uint32_t irValue;
    if (getIRAtTime(timestamp, irValue))
    {
      outputBuffer[outputIndex].ecg = ecgFillter(sample.ecg);
      outputBuffer[outputIndex].ir = irValue;
      outputBuffer[outputIndex].sampleNumber = sampleCounter;
      outputIndex++;
      sampleCounter++;

      if (outputIndex >= BUFFER_SIZE)
      {
        transferBuffer();
      }
    }
  }
}

void readPpg()
{
  sense.check();
  uint8_t sampleCount = sense.available();
  if (sampleCount == 0)
  {
    return;
  }

  if (!maxClockStarted)
  {
    nextPpgSampleTime = micros() - ((uint32_t)(sampleCount - 1) * MAX_PERIOD_US);
    maxClockStarted = true;
  }

  for (uint8_t i = 0; i < sampleCount && sense.available(); i++)
  {
    uint32_t red = sense.getRed();
    uint32_t ir = sense.getIR();
    sense.nextSample();
    storeIR(ir, nextPpgSampleTime);
    nextPpgSampleTime += MAX_PERIOD_US;
    redCalc[calcIndex] = red;
    irCalc[calcIndex] = ir;

    calcIndex++;

    if (calcIndex >= SPO2_WINDOW)
    {
      heartRate = 0;
      spo2 = 0;
      validHR = 0;
      validSpO2 = 0;
      calcIndex = 0;
    }
  }
}
