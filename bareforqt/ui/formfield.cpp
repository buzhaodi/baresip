#include "formfield.h"
#include "settingslabels.h"
#include <QtWidgets>
#include <memory>

void formField(QFormLayout *form, const QString &label, const QString &value,
               const QString &type, const QString &choices, const QString &hint, FieldUpdate update)
{
    if (type == "bool" || type == "enum") {
        auto *combo = new QComboBox;
        combo->addItem(QObject::tr("默认"), QString());
        const auto options = (type == "bool" ? QStringLiteral("yes,no") : choices).split(u',', Qt::SkipEmptyParts);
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
        if (type == "path" || type == "directory") {
            auto *row = new QWidget;
            auto *layout = new QHBoxLayout(row);
            layout->setContentsMargins(0, 0, 0, 0);
            auto *browse = new QPushButton(QObject::tr("浏览"));
            layout->addWidget(edit, 1);
            layout->addWidget(browse);
            const bool directory = type == "directory";
            QObject::connect(browse, &QPushButton::clicked, edit, [edit, update, directory] {
                const QString title = directory ? QObject::tr("选择录制目录")
                                                : QObject::tr("选择文件或填写路径");
                QFileDialog dialog(edit, title, edit->text());
                dialog.setFileMode(directory ? QFileDialog::Directory : QFileDialog::AnyFile);
                if (directory) {
                    dialog.setOption(QFileDialog::ShowDirsOnly);
                    dialog.setLabelText(QFileDialog::Accept, QObject::tr("选择此目录"));
                }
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

namespace {
void optionField(QFormLayout *form, const QString &label, const QString &value,
                 const DeviceOptions &options, const FieldUpdate &update)
{
    auto *combo = new QComboBox;
    combo->addItem(QObject::tr("默认"), QString());
    for (const auto &option : options)
        combo->addItem(option.label, option.value);
    if (!value.isEmpty() && combo->findData(value) < 0)
        combo->addItem(QObject::tr("原设置（当前不可用）：%1").arg(value), value);
    combo->setCurrentIndex(combo->findData(value));
    combo->setEnabled(combo->count() > 1);
    if (options.isEmpty())
        combo->setToolTip(QObject::tr("未发现可选设备。请检查连接，或在高级模块中启用对应的驱动。"));
    QObject::connect(combo, &QComboBox::currentIndexChanged, combo,
                     [combo, update] { update(combo->currentData().toString()); });
    form->addRow(label, combo);
}

void multipleField(QFormLayout *form, const QString &label, const QString &value,
                   const QStringList &options, const FieldUpdate &update)
{
    auto *select = new QToolButton;
    select->setToolButtonStyle(Qt::ToolButtonTextOnly);
    select->setPopupMode(QToolButton::InstantPopup);
    select->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *menu = new QMenu(select);
    select->setMenu(menu);
    auto selected = std::make_shared<QStringList>(value.split(u',', Qt::SkipEmptyParts));
    for (QString &entry : *selected)
        entry = entry.trimmed();
    const auto updateText = [select, selected] {
        select->setText(selected->isEmpty() ? QObject::tr("默认") : selected->join(", "));
    };
    updateText();
    const auto updateSelection = [selected, updateText, update] {
        updateText();
        update(selected->join(u','));
    };

    auto *reset = menu->addAction(QObject::tr("恢复默认"));
    menu->addSeparator();
    QStringList all = *selected;
    all.append(options);
    all.removeDuplicates();
    for (const auto &option : all) {
        const bool available = options.contains(option);
        auto *action = menu->addAction(available ? optionLabel(option) : QObject::tr("%1（原设置）").arg(option));
        action->setCheckable(true);
        action->setChecked(selected->contains(option));
        QObject::connect(action, &QAction::toggled, select, [selected, option, updateSelection](bool checked) {
            if (checked) {
                if (!selected->contains(option))
                    selected->append(option);
            } else {
                selected->removeAll(option);
            }
            updateSelection();
        });
    }
    QObject::connect(reset, &QAction::triggered, select, [menu, selected, updateSelection] {
        for (auto *action : menu->actions()) {
            if (action->isCheckable()) {
                QSignalBlocker blocker(action);
                action->setChecked(false);
            }
        }
        selected->clear();
        updateSelection();
    });
    select->setToolTip(QObject::tr("勾选的项目按选择顺序保存。"));
    form->addRow(label, select);
}
}

void configField(QFormLayout *form, const QString &key, const QString &value,
                 const QString &type, const QString &choices, const QString &hint,
                 const DeviceCatalog &catalog, FieldUpdate update)
{
    const auto label = fieldLabel(key);
    if (key == "audio_source")
        optionField(form, label, value, catalog.microphones, update);
    else if (key == "audio_player" || key == "audio_alert")
        optionField(form, label, value, catalog.speakers, update);
    else if (key == "video_source")
        optionField(form, label, value, catalog.cameras, update);
    else if (key == "video_size")
        formField(form, label, value, "enum", "320x240,640x480,854x480,960x540,1280x720,1920x1080", hint, std::move(update));
    else if (key == "video_fps")
        formField(form, label, value, "enum", "10,15,20,24,25,30,50,60", hint, std::move(update));
    else if (key == "video_startup_keyframes") {
        auto *enabled = new QCheckBox(label);
        enabled->setChecked(value.compare(QStringLiteral("no"), Qt::CaseInsensitive) != 0);
        QObject::connect(enabled, &QCheckBox::toggled, enabled, [update](bool checked) {
            update(checked ? QStringLiteral("yes") : QStringLiteral("no"));
        });
        form->addRow(enabled);
    } else if (key == "video_display")
        optionField(form, label, value, catalog.displays, update);
    else if (key == "audio_codecs")
        multipleField(form, label, value, catalog.audioCodecs, update);
    else if (key == "video_codecs")
        multipleField(form, label, value, catalog.videoCodecs, update);
    else if (key == "sip_transports" || key == "filter_registrar")
        multipleField(form, label, value, {"udp","tcp","tls","ws","wss"}, update);
    else if (key == "avformat_inputformat")
        optionField(form, label, value, catalog.inputFormats, update);
    else if (key == "avformat_decoder")
        optionField(form, label, value, catalog.videoDecoders, update);
    else if (key == "avcodec_h264enc")
        optionField(form, label, value, catalog.h264Encoders, update);
    else if (key == "avcodec_h264dec")
        optionField(form, label, value, catalog.h264Decoders, update);
    else if (key == "avcodec_h265enc")
        optionField(form, label, value, catalog.h265Encoders, update);
    else if (key == "avcodec_h265dec")
        optionField(form, label, value, catalog.h265Decoders, update);
    else if (key == "avcodec_hwaccel" || key == "avformat_hwaccel")
        formField(form, label, value, "enum", catalog.videoAccelerators.join(u','), hint, std::move(update));
    else if (key == "net_interface")
        formField(form, label, value, "enum", catalog.interfaces.join(u','), hint, std::move(update));
    else if (key == "codec2_mode")
        optionField(form, label, value, {{"0", "3200 bit/s"}, {"1", "2400 bit/s"}, {"2", "1600 bit/s"},
            {"3", "1400 bit/s"}, {"4", "1300 bit/s"}, {"5", "1200 bit/s"}, {"8", "700C bit/s"}}, update);
    else if (key == "aac_aot")
        optionField(form, label, value, {{"2", "AAC-LC"}, {"5", "HE-AAC"}, {"29", "HE-AAC v2"},
            {"23", "AAC-LD"}, {"39", "AAC-ELD"}}, update);
    else
        formField(form, label, value, type, choices, hint, std::move(update));
}
