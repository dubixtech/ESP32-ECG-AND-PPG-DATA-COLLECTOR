#include <Wire.h>
#include <SPI.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <BLE2901.h>
#include <Protocentral_ADS1292R.h>
#include <MAX30105.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Filters.h>
#include <Filters/BiQuad.hpp>
#include "esp_timer.h"
#include "config.h"

SPIClass SPI_ADS(HSPI);
SPIClass SPI_DISPLAY(VSPI);
Adafruit_ST7735 tft(&SPI_DISPLAY, TFT_CS, TFT_DC, TFT_RES);
Protocentral_ADS1292R ads(ADS_CS, ADS_DRDY, ADS_START, ADS_PWDN, SPI_ADS);
MAX30105 sense;

BLEServer *EcgServer = NULL;
BLECharacteristic *ECG_DATA = NULL;
BLECharacteristic *STATUS_DATA = NULL;
BLE2901 *descriptor_2901 = NULL;

bool deviceConnected = false;

#include "ECG_PPG.h"
#include "UI.h"

class Callbacks : public BLEServerCallbacks
{
  void onConnect(BLEServer *EcgServer)
  {
    deviceConnected = true;
      Serial.println(" client connectED");

  };

  void onDisconnect(BLEServer *EcgServer)
  {
    deviceConnected = false;
    if (streaming) streaming = false;
    BLEDevice::startAdvertising(); 
     Serial.println("Waiting a client connection to notify...");

  }
};

class CommandCallbacks : public BLECharacteristicCallbacks
{
  void onWrite(BLECharacteristic *pCharacteristic)
  {
String command = pCharacteristic->getValue();
    if (command == "START")//&& if !leadoff else set value to ("not ready")
    {
     Serial.println("STARTING");
      streaming = true;
      STATUS_DATA->setValue("OK");
    }
    else if (command == "STOP")
    {
      streaming = false;
      STATUS_DATA->setValue("STOPPED");
    }
  }
};

void IRAM_ATTR adsDRDY_ISR()
{
  adsReadyTime = micros();
  adsReady = true;
}

void setupBLE()
{
  BLEDevice::init("ECG DEVICE");
  BLEDevice::setMTU(247);
  EcgServer = BLEDevice::createServer();
  EcgServer->setCallbacks(new Callbacks());
  BLEService *EcgService = EcgServer->createService(SERVICE_UUID);
STATUS_DATA = EcgService->createCharacteristic( STATUS_UUID, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE);
STATUS_DATA->setValue("READY");
STATUS_DATA->setCallbacks(new CommandCallbacks());
  ECG_DATA = EcgService->createCharacteristic(DATA_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  ECG_DATA->addDescriptor(new BLE2902());
  descriptor_2901 = new BLE2901();
  descriptor_2901->setDescription("ECG AND PPG BINARY STREAM");
  ECG_DATA->addDescriptor(descriptor_2901);

  EcgService->start();

  BLEAdvertising *Advertising = BLEDevice::getAdvertising();
  Advertising->addServiceUUID(SERVICE_UUID);
  Advertising->setScanResponse(false);
  BLEDevice::startAdvertising();
  Serial.println("Waiting a client connection to notify...");
}

void sendPacket()
{
  if (deviceConnected && ECG_DATA != nullptr && packetReady && streaming)
  {
    ECG_DATA->setValue(
        (uint8_t *)&txPacket,
        sizeof(txPacket));
    ECG_DATA->notify();
    packetReady = false;
    setFlag = false;
  }
}
void setup()
{
  Serial.begin(115200);

  SPI_ADS.begin(ADS_SCK, ADS_MISO, ADS_MOSI, ADS_CS);
  SPI_DISPLAY.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);
  if (!sense.begin(Wire, I2C_SPEED_FAST))
  {
    Serial.println("MAX30105 NOT DETECTED!");
    while (true)
    {
      delay(100);
    }
  }
  sense.setup(
      60,  // LED brightness
      PPG_SAMPLE_AVERAGE,
      2,   // LED mode: Red + IR
      PPG_RATE_HZ,
      411, // pulse width
      4096 // ADC range
 );
  sense.enableFIFORollover();

    ADS1292R_Config cfg;
    cfg.dataRate = ADS1292R_DataRate::SPS_125;
   if (!ads.begin(cfg)) {
        Serial.println("ADS1292R initialization failed");
        while (1);
    } 
      attachInterrupt(
      digitalPinToInterrupt(ADS_DRDY),
      adsDRDY_ISR,
      FALLING);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(3);
  setupBLE();
}

void loop()
{
  readPpg();
  readEcg();
  sendPacket();
}
