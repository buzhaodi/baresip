#pragma once
#include "devices.h"

struct VideoDevices {
    bool canSend;
    QString description;
};

DeviceOptions linuxCameras();
VideoDevices configureVideoDevices();
