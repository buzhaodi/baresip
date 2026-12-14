#pragma once
#include <QString>

class QLabel;
class QHBoxLayout;
class QVBoxLayout;
class QBoxLayout;
class QPushButton;

QLabel *title(const QString &value, const char *name = "title");
QVBoxLayout *card(QHBoxLayout *parent, int stretch);
QPushButton *button(const QString &text, QBoxLayout *layout, bool primary = false);
void setConnected(QLabel *label, bool connected);
