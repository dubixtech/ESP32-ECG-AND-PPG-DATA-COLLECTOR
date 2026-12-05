#pragma once

#include <math.h>
#include <string.h>
#include <limits.h>


void drawHeartIcon(int x, int y, uint16_t color) {
  tft.fillCircle(x + 3, y + 3, 3, color);
  tft.fillCircle(x + 9, y + 3, 3, color);
  tft.fillTriangle( x, y + 4, x + 12, y + 4, x + 6, y + 12, color);
}

void drawSpO2Icon(int x, int y, uint16_t color) {
  tft.drawCircle(x + 7, y + 7, 7, color);
  tft.setTextSize(1);
  tft.setTextColor(color, BG_COLOR);
  tft.setCursor(x + 2, y + 4);
  tft.print("O2");
}

void drawGrid() {
traceHead = 0;
traceCount = 0;
displayDirty = false;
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
            frameBuffer[y0][x0] = ECG_COLOR;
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

int16_t mapECG(int32_t value) {
    value = constrain(value, ECG_MIN, ECG_MAX);
    int32_t y = map(value, ECG_MIN, ECG_MAX, GRAPH_HEIGHT - 1, 0);
    return constrain(y, 0, GRAPH_HEIGHT - 1);
}

void appendECGSample(int32_t sample) {
    uint32_t position = ecgWriteCount;
    ecgBuffer[position % ECG_BUFFER_SIZE] = sample;
    ecgWriteCount = position + 1;
}

void appendDisplaySample(int32_t sample) {
    traceHead = (
        traceHead + GRAPH_WIDTH - 1
    ) % GRAPH_WIDTH;
    traceY[traceHead] = mapECG(sample);

    if (traceCount < GRAPH_WIDTH) {
        traceCount++;
    }
    displayDirty = true;
}

void processNewSamples() {
    uint32_t writeSnapshot = ecgWriteCount;
    uint32_t available =
        writeSnapshot - displayReadCount;
    if (available > ECG_BUFFER_SIZE) {

        displayReadCount =
            writeSnapshot - ECG_BUFFER_SIZE;
        traceCount = 0;
    }
    while (displayReadCount != writeSnapshot) {
        int32_t sample =
            ecgBuffer[
                displayReadCount % ECG_BUFFER_SIZE
            ];
        appendDisplaySample(sample);
        displayReadCount++;
    }
}


void composeFrame() {
    for (int y = 0; y < GRAPH_HEIGHT; y++) {
    for (int x = 0; x < GRAPH_WIDTH; x++) {
            uint16_t pixel = BG_COLOR;
            // Minor grid.
       if ((x % 10 == 0) || (y % 10 == 0)) {
                pixel = GRID_MINOR;
            }
            // Major grid.
        if ((x % 50 == 0) || (y % 50 == 0)) {
                pixel = GRID_MAJOR;
            }
            frameBuffer[y][x] = pixel;
        }
    }
    if (traceCount == 1) {
        frameBuffer[traceY[traceHead]][0] = ECG_COLOR;
        return;
    }

    for (uint16_t x = 0; x < traceCount - 1; x++) {

        uint16_t index1 =
            (traceHead + x) % GRAPH_WIDTH;

        uint16_t index2 =
            (traceHead + x + 1) % GRAPH_WIDTH;

        drawTraceLine(
            x,
            traceY[index1],
            x + 1,
            traceY[index2]
        );
    }
    if (traceCount > 0) {

        uint16_t lastIndex =
            (traceHead + traceCount - 1) % GRAPH_WIDTH;
        frameBuffer[
            traceY[lastIndex]
        ][traceCount - 1] = ECG_COLOR;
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
    if (!displayDirty) {
        return;
    }
    if (
        (uint32_t)(nowMs - lastDisplayRefresh)
        >= DISPLAY_REFRESH_MS
    ) {
        lastDisplayRefresh = nowMs;
        composeFrame();
        updateTFT();
        displayDirty = false;
    }
}


