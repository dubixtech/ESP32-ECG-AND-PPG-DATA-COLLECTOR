#define TFT_BL 4
#define BUFFER_SIZE 25

#define SPO2_WINDOW 500
#define IR_HISTORY_SIZE 64
#define MAX_SAMPLE_RATE_HZ 200UL
#define MAX_SAMPLE_AVERAGE 4UL
#define MAX_PERIOD_US ((1000000UL * MAX_SAMPLE_AVERAGE) / MAX_SAMPLE_RATE_HZ)

uint32_t redCalc[SPO2_WINDOW];
uint32_t irCalc[SPO2_WINDOW];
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

