#pragma once

#include <math.h>
#include <string.h>
#include <limits.h>


void drawHeartIcon(int x, int y, uint16_t color) {
    tft.fillCircle(x + 3, y + 3, 3, color);
    tft.fillCircle(x + 9, y + 3, 3, color);
    tft.fillTriangle(
        x, y + 4,
        x + 12, y + 4,
        x + 6, y + 12,
        color
    );
}

void drawSpO2Icon(int x, int y, uint16_t color) {
    tft.drawCircle(x + 7, y + 7, 7, color);
    tft.setTextSize(1);
    tft.setTextColor(color, BG_COLOR);
    tft.setCursor(x + 2, y + 4);
    tft.print("O2");
}


void drawGrid() {
    tft.fillScreen(BG_COLOR);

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

    tft.drawFastHLine(0, HEADER_HEIGHT - 1, SCREEN_WIDTH, 0x4208 );
}

uint8_t mapECG(int32_t value) {
    value = constrain(value, ECG_MIN, ECG_MAX);
    return map(
        value,
        ECG_MIN,
        ECG_MAX,
        PANEL_HEIGHT - 1,
        0);
        }

uint8_t mapRESP(int32_t value) {
    value = constrain(value, RESP_MIN, RESP_MAX);
    return map(
        value,
        RESP_MIN,
        RESP_MAX,
        PANEL_HEIGHT - 1,
        0 );
}

void appendECGSample(int32_t ecgSample, int32_t respSample) {
    uint32_t position = ecgWriteCount;
    ecgBuffer[position % ECG_BUFFER_SIZE] = ecgSample;
    respBuffer[position % ECG_BUFFER_SIZE] = respSample;
    ecgWriteCount = position + 1;
}

void appendECGDisplayColumn(
    uint8_t minimumY,
    uint8_t maximumY,
    uint8_t middleY
) {
    ecgTraceHead =
        (ecgTraceHead + GRAPH_WIDTH - 1) % GRAPH_WIDTH;
    ecgTraceMinY[ecgTraceHead] = minimumY;
    ecgTraceMaxY[ecgTraceHead] = maximumY;
    ecgTraceMidY[ecgTraceHead] = middleY;
    if (ecgTraceCount < GRAPH_WIDTH) {
        ecgTraceCount++;
    }
}

void appendECGDisplaySample(int32_t ecg) {
    uint8_t y = mapECG(ecg);
    if (ecgColumnSampleCount == 0) {
        ecgColumnMinY = y;
        ecgColumnMaxY = y;
        ecgColumnSumY = y;
    } else {
        if (y < ecgColumnMinY) {
            ecgColumnMinY = y;
        }
        if (y > ecgColumnMaxY) {
            ecgColumnMaxY = y;
        }
        ecgColumnSumY += y;
    }
    ecgColumnSampleCount++;
    ecgDisplayAccumulator += ECG_DISPLAY_RATE;
    if (ecgDisplayAccumulator >= ECG_SAMPLE_RATE) {
        ecgDisplayAccumulator -= ECG_SAMPLE_RATE;
        uint8_t middleY =
        ecgColumnSumY / ecgColumnSampleCount;
        appendECGDisplayColumn(ecgColumnMinY, ecgColumnMaxY, middleY );
        ecgColumnMinY = PANEL_HEIGHT - 1;
        ecgColumnMaxY = 0;
        ecgColumnSampleCount = 0;
        ecgColumnSumY = 0;
    }
}

void appendRESPDisplaySample(int32_t resp) {
    respTraceHead =
        (respTraceHead + GRAPH_WIDTH - 1) % GRAPH_WIDTH;
    respTraceY[respTraceHead] = mapRESP(resp);
    if (respTraceCount < GRAPH_WIDTH) {
        respTraceCount++;
    }
}


void appendDisplaySample(int32_t ecg, int32_t resp) {
  appendECGDisplaySample(ecg);
  respDisplayAccumulator += RESP_DISPLAY_RATE;
    if (respDisplayAccumulator >= ECG_SAMPLE_RATE) {
        respDisplayAccumulator -= ECG_SAMPLE_RATE;
        appendRESPDisplaySample(resp);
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
        ecgTraceCount = 0;
        respTraceCount = 0;
        ecgDisplayAccumulator = 0;
        respDisplayAccumulator = 0;
        ecgColumnSampleCount = 0;
        ecgColumnSumY = 0;
        ecgColumnMinY = PANEL_HEIGHT - 1;
        ecgColumnMaxY = 0;
    }
    while (displayReadCount != writeSnapshot) {
        uint32_t index =
        displayReadCount % ECG_BUFFER_SIZE;
        int32_t ecg = ecgBuffer[index];
        int32_t resp = respBuffer[index];
        appendDisplaySample(ecg, resp);
        displayReadCount++;
    }
}


void drawFrameLine(int x0, int y0, int x1, int y1, int panelOffset, uint16_t color) {
    int dx = abs(x1 - x0);
    int dy = abs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int error = dx - dy;
    while (true) {
        if (x0 >= 0 && x0 < GRAPH_WIDTH && y0 >= 0 && y0 < PANEL_HEIGHT) {
            frameBuffer[
                panelOffset + y0
            ][x0] = color;
        }
        if (x0 == x1 && y0 == y1) break;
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


void drawECGWaveform() {
    if (ecgTraceCount == 0) return;
    for (uint16_t x = 0; x < ecgTraceCount; x++) {
        uint16_t index =
            (ecgTraceHead + x) % GRAPH_WIDTH;
        drawFrameLine( x, ecgTraceMinY[index], x, ecgTraceMaxY[index], ECG_PANEL_Y, ECG_COLOR );
        if (x > 0) {
            uint16_t previousIndex =
                (ecgTraceHead + x - 1) % GRAPH_WIDTH;
            drawFrameLine( x - 1, ecgTraceMidY[previousIndex], x,  ecgTraceMidY[index], ECG_PANEL_Y, ECG_COLOR );
        }
    }
}

void drawRESPWaveform() {
    if (respTraceCount == 0) return;
    if (respTraceCount == 1) {
        frameBuffer[
            RESP_PANEL_Y + respTraceY[respTraceHead]
        ][0] = RESP_COLOR;

        return;
    }
    for (uint16_t x = 0; x < respTraceCount - 1; x++) {
        uint16_t index1 =
            (respTraceHead + x) % GRAPH_WIDTH;
        uint16_t index2 =
            (respTraceHead + x + 1) % GRAPH_WIDTH;
        drawFrameLine(x, respTraceY[index1], x + 1, respTraceY[index2], RESP_PANEL_Y, RESP_COLOR);
    }
    uint16_t lastIndex =
        (respTraceHead + respTraceCount - 1) % GRAPH_WIDTH;
    frameBuffer[
        RESP_PANEL_Y + respTraceY[lastIndex]
    ][respTraceCount - 1] = RESP_COLOR;
}

void composeFrame() {
    for (int y = 0; y < GRAPH_HEIGHT; y++) {
    for (int x = 0; x < GRAPH_WIDTH; x++) {
            frameBuffer[y][x] = BG_COLOR;
             } }
    drawECGWaveform();
    drawRESPWaveform();
}


void updateTFT() {
    tft.startWrite();
    tft.setAddrWindow(GRAPH_X, GRAPH_Y, GRAPH_WIDTH, GRAPH_HEIGHT);
    tft.writePixels( &frameBuffer[0][0], GRAPH_WIDTH * GRAPH_HEIGHT, true);
    tft.endWrite();
    tft.setTextSize(1);
    tft.setTextColor(ECG_COLOR, BG_COLOR);
    tft.setCursor(3, GRAPH_Y + 2);
    tft.print("ECG");
    tft.setTextColor(RESP_COLOR, BG_COLOR);
    tft.setCursor(3, GRAPH_Y + RESP_PANEL_Y + 2);
    tft.print("RESP");
}


void refreshGraphDisplay() {
    processNewSamples();
    uint32_t nowMs = millis();
    if (!displayDirty) return;
    if ((uint32_t)(nowMs - lastDisplayRefresh) >= DISPLAY_REFRESH_MS) {
        lastDisplayRefresh = nowMs;
        composeFrame();
        updateTFT();
        displayDirty = false;
    }
}


