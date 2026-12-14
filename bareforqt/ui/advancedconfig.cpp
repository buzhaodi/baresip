#include "advancedconfig.h"
#include <QtWidgets>

AdvancedConfig::AdvancedConfig(QStringList &config, QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    auto *show = new QPushButton(tr("显示配置原文"));
    auto *editor = new QPlainTextEdit;
    editor->hide();
    layout->addWidget(show);
    layout->addWidget(editor, 1);
    connect(show, &QPushButton::clicked, editor, [&config, editor, show] {
        editor->setPlainText(config.join(u'\n'));
        editor->show();
        show->hide();
    });
    connect(editor, &QPlainTextEdit::textChanged, editor, [&config, editor] {
        config = editor->toPlainText().split(u'\n');
    });
}
