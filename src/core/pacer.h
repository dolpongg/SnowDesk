#pragma once

namespace snow {

// Keeps frames on a steady beat however long each one takes to draw.
class Pacer {
public:
    // Seconds to wait from now until the next frame is due.
    double wait(double now, double period);

private:
    double due_ = 0;
    bool started_ = false;
};

}  // namespace snow
