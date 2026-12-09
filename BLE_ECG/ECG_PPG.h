#pragma once

#include <Arduino.h>
#include <MAX30105.h>
#include <Protocentral_ADS1292R.h>
#include "spo2_algorithm.h"
#include "config.h"
#include "UI.h"
#include "filter.h"


void transferBuffer();

void storeIR(uint32_t ir, uint32_t timestamp)  {
    irHistory[irWriteIndex].ir = ir;
    irHistory[irWriteIndex].timestamp = timestamp;
    irWriteIndex = (irWriteIndex + 1) % IR_HISTORY_SIZE;

    if (irCount < IR_HISTORY_SIZE) {
        irCount++;
    }
}

bool getIRTimeRange(uint32_t &oldestTime, uint32_t &newestTime)
{
    if (irCount == 0) {
        return false;
    }
    uint8_t oldest =
        (irWriteIndex + IR_HISTORY_SIZE - irCount)
        % IR_HISTORY_SIZE;

    uint8_t newest =
        (irWriteIndex + IR_HISTORY_SIZE - 1)
        % IR_HISTORY_SIZE;
    oldestTime = irHistory[oldest].timestamp;
    newestTime = irHistory[newest].timestamp;

    return true;
}

bool getIRAtTime(uint32_t targetTime, uint32_t &result)
{
    if (irCount < 2) {
        return false;
    }
    uint8_t oldest =
        (irWriteIndex + IR_HISTORY_SIZE - irCount)
        % IR_HISTORY_SIZE;
    for (uint8_t i = 0; i < irCount - 1; i++) {
        uint8_t index1 = (oldest + i) % IR_HISTORY_SIZE;
        uint8_t index2 = (oldest + i + 1) % IR_HISTORY_SIZE;
        IRSample a = irHistory[index1];
        IRSample b = irHistory[index2];
        if ((int32_t)(targetTime - a.timestamp) >= 0 && (int32_t)(b.timestamp - targetTime) >= 0)  {
            uint32_t interval = b.timestamp - a.timestamp;
            if (interval == 0)  {
                result = a.ir;
                return true;
            }
            uint32_t elapsed = targetTime - a.timestamp;
            int64_t difference =
                (int64_t)b.ir - (int64_t)a.ir;
            int64_t interpolated =
                (int64_t)a.ir +
                (difference * elapsed) / interval;
            if (interpolated < 0)
                interpolated = 0;
            if (interpolated > UINT32_MAX)
                interpolated = UINT32_MAX;
            result = (uint32_t)interpolated;

            return true;
        }
    }

    return false;
}

void queueECG( int32_t ecg, uint32_t timestamp, bool leadOff) {
    if (ecgPendingCount >= ECG_PENDING_SIZE)
    {        ecgPendingRead =
            (ecgPendingRead + 1) % ECG_PENDING_SIZE;
        ecgPendingCount--;
    }
    ECGPendingSample &item = ecgPending[ecgPendingWrite];
    item.ecg = ecg;
    item.timestamp = timestamp;
    item.leadOff = leadOff;
    ecgPendingWrite =
    (ecgPendingWrite + 1) % ECG_PENDING_SIZE;
    ecgPendingCount++;
}

void appendSynchronizedSample(int32_t ecg, uint32_t ir, bool leadOff){
    if (outputIndex >= BUFFER_SIZE) {
        return;
    }
    outputBuffer[outputIndex].ecg = ecg;
    outputBuffer[outputIndex].ir = ir;
    outputBuffer[outputIndex].sampleNumber = sampleCounter;
    outputIndex++;
    sampleCounter++;
    if (leadOff)
    {
        setFlag = true;
    }
    if (outputIndex >= BUFFER_SIZE)
    {
        transferBuffer();
    }
}

void processPendingECG(){
 while (ecgPendingCount > 0)  {
        ECGPendingSample &item = ecgPending[ecgPendingRead];
        uint32_t oldestTime;
        uint32_t newestTime;
 if (!getIRTimeRange(oldestTime, newestTime)) return;
 if ((int32_t)(item.timestamp - newestTime) > 0) return;
 if ((int32_t)(oldestTime - item.timestamp) > 0) {
            ecgPendingRead = (ecgPendingRead + 1) % ECG_PENDING_SIZE;
            ecgPendingCount--;
            continue;
        }
        uint32_t irValue;
 if (!getIRAtTime(item.timestamp, irValue))  return;
        appendSynchronizedSample(item.ecg, irValue, item.leadOff);
        ecgPendingRead = (ecgPendingRead + 1) % ECG_PENDING_SIZE;
        ecgPendingCount--;
    }
}

void transferBuffer() {
    if (outputIndex < BUFFER_SIZE) {
        return;
    }
    txPacket.magic = 0x4354;
    txPacket.version = 1;
    txPacket.packetNumber = packetCounter++;
    txPacket.HEARTRATE = heartRate;
    txPacket.SPO2 = spo2;
    txPacket.flag = setFlag ? 1 : 0;
    for (uint8_t i = 0; i < BUFFER_SIZE; i++)  {
        txPacket.ECG[i] = outputBuffer[i].ecg;
        txPacket.PPG[i] = outputBuffer[i].ir;
    }
    outputIndex = 0;
    setFlag = false;
    packetReady = true;
}

void readEcg()  {
    bool ready;
    uint32_t timestamp;
    noInterrupts();
    ready = adsReady;
    timestamp = adsReadyTime;
    adsReady = false;
    interrupts();
    if (!ready) {
        return;
    }
    ADS1292R_Sample sample;
    if (ads.available() && ads.read(sample))  {
        int32_t ecg_value =  (int32_t)filterSignal(ECG, (float)sample.ecg);
        int32_t resp_value =  (int32_t)filterSignal(RESP, (float)sample.ecg);
        bool leadoff = (sample.leadOff != 0);
        appendECGSample(ecg_value, resp_value);
        refreshGraphDisplay();
        queueECG( ecg_value, timestamp, leadoff);
        processPendingECG();
    }
}

void readPpg()  {
    sense.check();
    uint8_t sampleCount = sense.available();
    if (sampleCount == 0)   return;
    uint32_t pollTime = micros();
    if (!maxClockStarted) {
        nextPpgSampleTime = pollTime - (uint32_t)((sampleCount - 1) * PPG_PERIOD_US) - (PPG_PERIOD_US / 2);
        maxClockStarted = true;
    }
    for (uint8_t i = 0; i < sampleCount && sense.available(); i++) {
        uint32_t red = sense.getRed();
        uint32_t ir = sense.getIR();
        sense.nextSample();
        storeIR(ir, nextPpgSampleTime);
        nextPpgSampleTime += PPG_PERIOD_US;
        redCalc[calcIndex] = red;
        irCalc[calcIndex] = ir;
        calcIndex++;
  if (calcIndex >= SPO2_WINDOW)  {
    int32_t calculatedSpO2;
    int32_t calculatedHeartRate;

    maxim_heart_rate_and_oxygen_saturation( // NOTE: GO TO C:\Users\$\Documents\Arduino\libraries\DevLab_MAX30102\src\spo2_algorithm.cpp
        irCalc,                             //AND CHANGE FreqS = 25 TO 200 FOR CORRECT HEART RATE AND SPO2 CALCULATIONS
        SPO2_WINDOW,
        redCalc,
        &calculatedSpO2,
        &validSpO2,
        &calculatedHeartRate,
        &validHR
    );

    if (validHR && calculatedHeartRate > 0)    heartRate = calculatedHeartRate;
    if (validSpO2 && calculatedSpO2 > 0 && calculatedSpO2 <= 100)  spo2 = calculatedSpO2;
    calcIndex = 0;
  }
  }
    processPendingECG();
}
