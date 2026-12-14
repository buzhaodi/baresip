#pragma once
#include <QString>

struct VideoDevices {
    bool canSend;
    QString description;
};

VideoDevices configureVideoDevices();
