#pragma once
#include <QImage>

struct vidisp;

struct VideoFrames {
    QImage remote;
    QImage local;
};

class VideoDisplay {
public:
    int start();
    void stop();
    VideoFrames framesFor(quintptr stream);
private:
    struct vidisp *display = nullptr;
};
