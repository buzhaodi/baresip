#include "formfield.h"
#include "settingslabels.h"
#include <QtWidgets>

void formField(QFormLayout *form, const QString &label, const QString &value,
               const QString &type, const QString &choices, const QString &hint, FieldUpdate update)
{
    if (type == "bool" || type == "enum") {
        auto *combo = new QComboBox;
        combo->addItem(QObject::tr("默认"), QString());
        const auto options = (type == "bool" ? QStringLiteral("yes,no") : choices).split(u',');
        for (const auto &option : options)
            combo->addItem(optionLabel(option), option);
        if (!value.isEmpty() && combo->findData(value) < 0)
            combo->addItem(value, value);
        combo->setCurrentIndex(combo->findData(value));
        QObject::connect(combo, &QComboBox::currentIndexChanged, combo,
                         [combo, update] { update(combo->currentData().toString()); });
        form->addRow(label, combo);
    } else if (type == "apply") {
        auto *list = new QPlainTextEdit(value);
        list->setPlaceholderText(QObject::tr("每行填写一项"));
        list->setMaximumHeight(88);
        QObject::connect(list, &QPlainTextEdit::textChanged, list,
                         [list, update] { update(list->toPlainText()); });
        form->addRow(label, list);
    } else {
        auto *edit = new QLineEdit(value);
        edit->setPlaceholderText(hint.isEmpty() ? QObject::tr("默认") : hint);
        if (type == "secret")
            edit->setEchoMode(QLineEdit::Password);
        if (type == "u32")
            edit->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,10}"), edit));
        if (type == "float" || type == "double")
            edit->setValidator(new QDoubleValidator(edit));
        if (type == "path") {
            auto *row = new QWidget;
            auto *layout = new QHBoxLayout(row);
            layout->setContentsMargins(0, 0, 0, 0);
            auto *browse = new QPushButton(QObject::tr("浏览"));
            layout->addWidget(edit, 1);
            layout->addWidget(browse);
            QObject::connect(browse, &QPushButton::clicked, edit, [edit, update] {
                QFileDialog dialog(edit, QObject::tr("选择文件或填写路径"), edit->text());
                dialog.setFileMode(QFileDialog::AnyFile);
                if (dialog.exec() == QDialog::Accepted) {
                    edit->setText(dialog.selectedFiles().value(0));
                    update(edit->text());
                }
            });
            form->addRow(label, row);
        } else {
            form->addRow(label, edit);
        }
        QObject::connect(edit, &QLineEdit::textEdited, edit, std::move(update));
    }
}
