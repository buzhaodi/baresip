#include "widgets.h"
#include <QtWidgets>

QLabel *title(const QString &value, const char *name)
{
    auto *label = new QLabel(value);
    label->setTextFormat(Qt::PlainText);
    label->setObjectName(name);
    return label;
}

QVBoxLayout *card(QHBoxLayout *parent, int stretch)
{
    auto *widget = new QWidget;
    widget->setObjectName("card");
    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(19, 16, 19, 16);
    layout->setSpacing(11);
    parent->addWidget(widget, stretch);
    return layout;
}

QPushButton *button(const QString &text, QBoxLayout *layout, bool primary)
{
    auto *result = new QPushButton(text);
    result->setProperty("primary", primary);
    layout->addWidget(result);
    return result;
}

void setConnected(QLabel *label, bool connected)
{
    if (label->property("connected").toBool() != connected) {
        label->setProperty("connected", connected);
        label->style()->unpolish(label);
        label->style()->polish(label);
    }
}
