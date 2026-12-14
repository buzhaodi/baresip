#pragma once
#include <QWidget>

class AdvancedConfig : public QWidget {
public:
    explicit AdvancedConfig(QStringList &config, QWidget *parent = nullptr);
};
