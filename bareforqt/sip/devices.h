#pragma once
#include <QList>
#include <QString>
#include <QStringList>

struct DeviceOption {
    QString value;
    QString label;
};

using DeviceOptions = QList<DeviceOption>;

struct DeviceCatalog {
    DeviceOptions microphones;
    DeviceOptions speakers;
    DeviceOptions cameras;
    DeviceOptions displays;
    QStringList audioCodecs;
    QStringList videoCodecs;
    QStringList interfaces;
    DeviceOptions inputFormats;
    DeviceOptions videoDecoders;
    DeviceOptions h264Encoders, h264Decoders;
    DeviceOptions h265Encoders, h265Decoders;
    QStringList videoAccelerators;
};

DeviceCatalog collectDevices();
