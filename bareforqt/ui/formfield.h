#pragma once
#include "sip/devices.h"
#include <QString>
#include <functional>

class QFormLayout;
using FieldUpdate = std::function<void(const QString &)>;

void formField(QFormLayout *form, const QString &label, const QString &value,
               const QString &type, const QString &choices, const QString &hint, FieldUpdate update);

void configField(QFormLayout *form, const QString &key, const QString &value,
                 const QString &type, const QString &choices, const QString &hint,
                 const DeviceCatalog &catalog, FieldUpdate update);
