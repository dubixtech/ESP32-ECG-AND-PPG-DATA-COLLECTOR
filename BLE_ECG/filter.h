#ifndef FILTERS_H
#define FILTERS_H
#include <Arduino.h>
#include <math.h>

#define FILTER_SAMPLE_RATE 125.0f
#define ECG_HIGH_PASS 0.5f
#define ECG_LOW_PASS  40.0f
#define RESP_HIGH_PASS 0.1f
#define RESP_LOW_PASS  1.0f

enum SignalType {
    ECG,
    RESP
};

struct Biquad {
    float b0, b1, b2;
    float a1, a2;
    float x1 = 0.0f;
    float x2 = 0.0f;
    float y1 = 0.0f;
    float y2 = 0.0f;

    float process(float input) {
        float output =
            b0 * input +
            b1 * x1 +
            b2 * x2 -
            a1 * y1 -
            a2 * y2;

        x2 = x1;
        x1 = input;
        y2 = y1;
        y1 = output;
        return output;
    }

    void reset() {
        x1 = 0;
        x2 = 0;
        y1 = 0;
        y2 = 0;
    }
};

Biquad ecgHP;
Biquad ecgLP;
Biquad respHP;
Biquad respLP;

void initLowPass(Biquad &f,
                 float cutoff,
                 float sampleRate) {

    float K = tanf(PI * cutoff / sampleRate);
    float K2 = K * K;
    float norm = 1.0f /
        (1.0f + 1.41421356f * K + K2);
    f.b0 = K2 * norm;
    f.b1 = 2.0f * f.b0;
    f.b2 = f.b0;
    f.a1 = 2.0f * (K2 - 1.0f) * norm;
    f.a2 = (1.0f - 1.41421356f * K + K2) * norm;
    f.reset();
}

void initHighPass(Biquad &f,
                  float cutoff,
                  float sampleRate) {
    float K = tanf(PI * cutoff / sampleRate);
    float K2 = K * K;
    float norm = 1.0f / (1.0f + 1.41421356f * K + K2);
    f.b0 = norm;
    f.b1 = -2.0f * norm;
    f.b2 = norm;
    f.a1 = 2.0f * (K2 - 1.0f) * norm;
    f.a2 = (1.0f - 1.41421356f * K + K2) * norm;
    f.reset();
}

void initFilters() {
    initHighPass(ecgHP,
                 ECG_HIGH_PASS,
                 FILTER_SAMPLE_RATE);
    initLowPass(ecgLP,
                ECG_LOW_PASS,
                FILTER_SAMPLE_RATE);
    initHighPass(respHP,
                 RESP_HIGH_PASS,
                 FILTER_SAMPLE_RATE);
    initLowPass(respLP,
                RESP_LOW_PASS,
                FILTER_SAMPLE_RATE);
}


float filterSignal(SignalType type, float input) {

    switch (type) {
        case ECG:
            input = ecgHP.process(input);
            return ecgLP.process(input);

        case RESP:
            input = respHP.process(input);
            return respLP.process(input);

        default:
            return input;
    }
}

#endif
