// Checks how gradients are sampled with and without "loop". From the repo root:
//   g++ -std=c++17 tests/GradientTest.cpp src/Gradients.cpp -lshell32 -o GradientTest.exe
#include "../src/Gradients.h"
#include <cmath>
#include <cstdio>

namespace {
    int failures = 0;

    void Check(bool ok, const char* what, float value) {
        std::printf("%s  %s (%.3f)\n", ok ? "PASS" : "FAIL", what, value);
        if (!ok) failures++;
    }

    bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }
}

int main() {
    // Black to white as the loader builds it: the first colour is added to the end for cycling
    Gradient gradient;
    gradient.colors = {{0, 0, 0, 1}, {1, 1, 1, 1}, {0, 0, 0, 1}};
    gradient.written = 2;

    Check(Near(gradient.Sample(0.5f).x, 1.0f), "loop: white halfway along a bar", gradient.Sample(0.5f).x);
    Check(Near(gradient.Sample(1.0f).x, 0.0f), "loop: back to black at the end of a bar", gradient.Sample(1.0f).x);

    gradient.loop = false;
    Check(Near(gradient.Sample(0.5f).x, 0.5f), "no loop: grey halfway along a bar", gradient.Sample(0.5f).x);
    Check(Near(gradient.Sample(1.0f).x, 1.0f), "no loop: ends on the last colour", gradient.Sample(1.0f).x);
    Check(Near(gradient.Cycle(0.75f).x, 0.5f), "no loop: a colour cycle still blends back", gradient.Cycle(0.75f).x);

    return failures;
}
