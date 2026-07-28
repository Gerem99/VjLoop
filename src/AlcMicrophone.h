// AlcMicrophone - microphone level/waveform input via ofSoundStream.
// Stands in for org.alchemy.core.AlcMicrophone (Alchemy project, GPL v3).
// Levels are scaled to roughly match the Java byte-sample range (0..128).
#pragma once
#include "ofMain.h"

class AlcMicrophone : public ofBaseSoundInput {
public:
    static AlcMicrophone& get() {
        static AlcMicrophone instance;
        return instance;
    }

    void start() {
        users++;
        if (running) return;
        ofSoundStreamSettings settings;
        settings.setInListener(this);
        settings.sampleRate = 44100;
        settings.numInputChannels = 1;
        settings.numOutputChannels = 0;
        settings.bufferSize = 256;
        running = stream.setup(settings);
        if (!running) ofLogError("AlcMicrophone") << "Could not open microphone input";
    }

    void stop() {
        if (users > 0) users--;
        if (users == 0 && running) {
            stream.close();
            running = false;
        }
    }

    void audioIn(ofSoundBuffer& input) override {
        std::lock_guard<std::mutex> lock(mtx);
        samples.resize(input.getNumFrames());
        double sum = 0;
        for (size_t i = 0; i < input.getNumFrames(); i++) {
            float s = input.getSample(i, 0);
            samples[i] = s;
            sum += fabsf(s);
        }
        // Match Java AlcMicrophone.getMicLevel(): average absolute
        // amplitude of 8-bit samples (0..128 scale)
        level = (float)(sum / std::max<size_t>(1, input.getNumFrames())) * 128.0f;
    }

    // Average level, 0..~128
    float getMicLevel() {
        std::lock_guard<std::mutex> lock(mtx);
        return level;
    }

    // Latest waveform, scaled to 16-bit sample range like the Java int[]
    std::vector<float> getSamples16() {
        std::lock_guard<std::mutex> lock(mtx);
        std::vector<float> out(samples.size());
        for (size_t i = 0; i < samples.size(); i++) out[i] = samples[i] * 32768.0f;
        return out;
    }

private:
    AlcMicrophone() {}
    ofSoundStream stream;
    std::mutex mtx;
    std::vector<float> samples;
    float level = 0;
    bool running = false;
    int users = 0;
};
