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
#include "esp_timer.h"
#include "config.h"

SPIClass SPI_ADS(HSPI);
SPIClass SPI_DISPLAY(VSPI);
Adafruit_ST7735 tft(&SPI_DISPLAY, TFT_CS, TFT_DC, TFT_RES);
Protocentral_ADS1292R ads(ADS_CS, ADS_DRDY, ADS_START, ADS_PWDN, SPI_ADS);
MAX30105 sense;

BLEServer *EcgServer = NULL;
BLECharacteristic *ECG_DATA = NULL;
BLE2901 *descriptor_2901 = NULL;

bool deviceConnected = false;

#include "ECG_PPG.h"
#include "UI.h"

class Callbacks : public BLEServerCallbacks
{
  void onConnect(BLEServer *EcgServer)
  {
    deviceConnected = true;
  };

  void onDisconnect(BLEServer *EcgServer)
  {
    deviceConnected = false;
    BLEDevice::startAdvertising();
  }
};

void IRAM_ATTR adsDRDY_ISR()
{
  adsReadyTime = micros();
  adsReady = true;
}

void setupBLE()
{
  BLEDevice::init("ECG");
  BLEDevice::setMTU(247);
  EcgServer = BLEDevice::createServer();
  EcgServer->setCallbacks(new Callbacks());
  BLEService *EcgService = EcgServer->createService(SERVICE_UUID);

  ECG_DATA = EcgService->createCharacteristic(CHARACTERISTIC_UUID, BLECharacteristic::PROPERTY_NOTIFY);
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
  if (deviceConnected && ECG_DATA != nullptr && packetReady)
  {
    ECG_DATA->setValue(
        (uint8_t *)&txPacket,
        sizeof(txPacket));
    ECG_DATA->notify();
    packetReady = false;
  }
}
void setup()
{
  Serial.begin(115200);

  SPI_ADS.begin(ADS_SCK, ADS_MISO, ADS_MOSI, ADS_CS);
  SPI_DISPLAY.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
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
      MAX_SAMPLE_AVERAGE,
      2,   // LED mode: Red + IR
      MAX_SAMPLE_RATE_HZ,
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
