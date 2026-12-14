#pragma once
#include <QHash>
#include <QImage>
#include <QMutex>

struct vidisp;

class VideoDisplay {
public:
    int start();
    void stop();
    QImage frame(quintptr stream);
private:
    struct vidisp *display = nullptr;
    QMutex mutex;
    QHash<quintptr, QImage> frames;
};
