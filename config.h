#pragma once

#define SERVICE_UUID "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define I2C_SDA 23
#define I2C_SCL 22
#define ADS_SCK 13
#define ADS_MISO 14
#define ADS_MOSI 27
#define ADS_CS 26
#define ADS_DRDY 25
#define ADS_START 33
#define ADS_PWDN 32
#define TFT_SCK 19
#define TFT_MOSI 18
#define TFT_RES 5
#define TFT_DC 17
#define TFT_CS 16
#define TFT_BL 4
#define BUFFER_SIZE 25
#define SPO2_WINDOW 500
#define IR_HISTORY_SIZE 64
#define MAX_SAMPLE_RATE_HZ 200UL
#define MAX_SAMPLE_AVERAGE 4UL
#define MAX_PERIOD_US ((1000000UL * MAX_SAMPLE_AVERAGE) / MAX_SAMPLE_RATE_HZ)
#define SCREEN_WIDTH  160
#define SCREEN_HEIGHT 128
#define HEADER_HEIGHT 30
#define GRAPH_X       0
#define GRAPH_Y       32
#define GRAPH_WIDTH   160
#define GRAPH_HEIGHT  96
#define ECG_COLOR     ST77XX_GREEN
#define BG_COLOR      ST77XX_BLACK
#define GRID_MINOR    0x2104
#define GRID_MAJOR    0x4208
#define ECG_MIN      -500
#define ECG_MAX      1200
#define ECG_SAMPLE_RATE       125
#define ECG_HISTORY_SECONDS   30
#define ECG_BUFFER_SIZE       (ECG_SAMPLE_RATE * ECG_HISTORY_SECONDS)
#define SAMPLE_INTERVAL_US    8000UL
#define DISPLAY_REFRESH_MS 20
#define PIXEL_INTERVAL_US   40000UL
#define GROUP_SIZE 5
int32_t ecgBuffer[ECG_BUFFER_SIZE];
uint8_t traceLayer[GRAPH_HEIGHT][GRAPH_WIDTH];
uint16_t frameBuffer[GRAPH_HEIGHT][GRAPH_WIDTH];
uint32_t redCalc[SPO2_WINDOW];
uint32_t irCalc[SPO2_WINDOW];
uint16_t ecgWriteIndex = 0;
uint16_t samplesStored = 0;
uint16_t displayReadIndex = 0;
uint32_t lastSampleTime = 0;
uint32_t sampleNumber = 0;
uint32_t lastDisplayRefresh = 0;
int32_t sampleSum = 0;
int32_t groupMinimum = INT32_MAX;
int32_t groupMaximum = INT32_MIN;
uint8_t groupCount = 0;
int16_t previousY = GRAPH_HEIGHT / 2;
bool firstPoint = true;
uint16_t calcIndex = 0;
uint8_t irWriteIndex = 0;
uint8_t irCount = 0;
int32_t heartRate = 0;
int32_t spo2 = 0;
int8_t validHR = 0;
int8_t validSpO2 = 0;
uint32_t packetCounter = 0;
bool packetReady = false;
volatile bool adsReady = false;
volatile uint32_t adsReadyTime = 0;
uint32_t sampleCounter = 0;
uint32_t nextPpgSampleTime = 0;
bool maxClockStarted = false;

struct __attribute__((packed)) BinaryPacket
{
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint32_t packetNumber;

    int32_t ECG[BUFFER_SIZE];
    uint32_t PPG[BUFFER_SIZE];

    int16_t HEARTRATE;
    int16_t SPO2;
};

BinaryPacket txPacket;
