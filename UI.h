#pragma once

#include <math.h>
#include <string.h>
#include <limits.h>


void drawHeartIcon(int x, int y, uint16_t color) {
  tft.fillCircle(x + 3, y + 3, 3, color);
  tft.fillCircle(x + 9, y + 3, 3, color);
  tft.fillTriangle( x, y + 4, x + 12, y + 4, x + 6, y + 12, color);
}

void drawSpO2Icon(int x, int y, uint16_t color) {// text for now
  tft.drawCircle(x + 7, y + 7, 7, color);
  tft.setTextSize(1);
  tft.setTextColor(color, BG_COLOR);
  tft.setCursor(x + 2, y + 4);
  tft.print("O2");
}

void drawGrid() {
  memset(traceLayer, 0, sizeof(traceLayer));
  tft.fillScreen(BG_COLOR);
  tft.fillRect(0, 0, SCREEN_WIDTH, HEADER_HEIGHT, BG_COLOR);

  drawHeartIcon(5, 6, ST77XX_RED);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE, BG_COLOR);
  tft.setCursor(22, 3);
  tft.print("ECG");
  tft.setTextSize(2);
  tft.setTextColor(ECG_COLOR, BG_COLOR);
  tft.setCursor(22, 14);
  tft.print(heartRate);
  tft.setTextSize(1);
  tft.print(" BPM");

  drawSpO2Icon(94, 5, ST77XX_CYAN);

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE, BG_COLOR);
  tft.setCursor(111, 3);
  tft.print("SpO2");
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN, BG_COLOR);
  tft.setCursor(111, 14);
  tft.print(spo2);
  tft.print("%");

  tft.drawFastHLine(
    0,
    HEADER_HEIGHT - 1,
    SCREEN_WIDTH,
    GRID_MAJOR
  );
}

void shiftWaveformRight() {
  for (int y = 0; y < GRAPH_HEIGHT; y++) {
    memmove(
      &traceLayer[y][1],
      &traceLayer[y][0],
      GRAPH_WIDTH - 1
    );
    traceLayer[y][0] = 0;
  }
}

void drawTraceLine(int x0, int y0, int x1, int y1) {
  int dx = abs(x1 - x0);
  int dy = abs(y1 - y0);
  int sx = (x0 < x1) ? 1 : -1;
  int sy = (y0 < y1) ? 1 : -1;
  int error = dx - dy;

  while (true) {
    if (
      x0 >= 0 && x0 < GRAPH_WIDTH &&
      y0 >= 0 && y0 < GRAPH_HEIGHT
    ) {
      traceLayer[y0][x0] = 1;
    }
    if (x0 == x1 && y0 == y1) {
      break;
    }
    int e2 = 2 * error;
    if (e2 > -dy) {
      error -= dy;
      x0 += sx;
    }
    if (e2 < dx) {
      error += dx;
      y0 += sy;
    }
  }
}


void appendECGSample(int32_t sample) {
  ecgBuffer[ecgWriteIndex] = sample;
  ecgWriteIndex++;
  if (ecgWriteIndex >= ECG_BUFFER_SIZE) {
    ecgWriteIndex = 0;
  }
  if (samplesStored < ECG_BUFFER_SIZE) {
    samplesStored++;
  }
}

void processSampleGroup() {
  if (groupCount == 0) {
    return;
  }
  int32_t average = sampleSum / groupCount;
  if (groupMaximum > average + 350) {
    average = (average * 3 + groupMaximum) / 4;
  }
  int16_t newY = map(average, ECG_MIN, ECG_MAX, GRAPH_HEIGHT - 1, 0);
  shiftWaveformRight();
  if (!firstPoint) {
    drawTraceLine(0, newY, 1, previousY);
  } 
  else 
  {
    firstPoint = false;
  }
  previousY = newY;
  sampleSum = 0;
  groupMinimum = INT32_MAX;
  groupMaximum = INT32_MIN;
  groupCount = 0;
}

void processNewSamples() {
  while (displayReadIndex != ecgWriteIndex) {
    int32_t sample = ecgBuffer[displayReadIndex];
    sampleSum += sample;
    if (sample < groupMinimum) {
      groupMinimum = sample;
    }
    if (sample > groupMaximum) {
      groupMaximum = sample;
    }
    groupCount++;
    displayReadIndex++;
    if (displayReadIndex >= ECG_BUFFER_SIZE) {
      displayReadIndex = 0;
    }
    if (groupCount >= GROUP_SIZE) {
      processSampleGroup();
    }
  }
}

void composeFrame() {
  for (int y = 0; y < GRAPH_HEIGHT; y++) {
    for (int x = 0; x < GRAPH_WIDTH; x++) {
      uint16_t pixel = BG_COLOR;
      // Minor grid
      if ((x % 10 == 0) || (y % 10 == 0)) {
        pixel = GRID_MINOR;
      }
      // Major grid
      if ((x % 50 == 0) || (y % 50 == 0)) {
        pixel = GRID_MAJOR;
      }
      if (traceLayer[y][x]) {
        pixel = ECG_COLOR;
      }
      frameBuffer[y][x] = pixel;
    }
  }
}

void updateTFT() {
  tft.startWrite();
  tft.setAddrWindow(
    GRAPH_X,
    GRAPH_Y,
    GRAPH_WIDTH,
    GRAPH_HEIGHT
  );
  tft.writePixels(
    &frameBuffer[0][0],
    GRAPH_WIDTH * GRAPH_HEIGHT,
    true
  );
  tft.endWrite();
}

void refreshGraphDisplay() {
   processNewSamples();
  uint32_t nowMs = millis();
  if ((uint32_t)(nowMs - lastDisplayRefresh) >= DISPLAY_REFRESH_MS) {
    lastDisplayRefresh += DISPLAY_REFRESH_MS;
  composeFrame();
  updateTFT();
  }
}


