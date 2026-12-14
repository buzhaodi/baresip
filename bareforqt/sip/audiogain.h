#pragma once

struct audio;

namespace AudioGain {
struct Levels {
    int microphone = -1;
    int speaker = -1;
};

void start();
void stop();
Levels levels(const struct audio *audio);
void set(const struct audio *audio, bool transmit, int percent);
}
