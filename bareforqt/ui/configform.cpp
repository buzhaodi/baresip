#include "configform.h"
#include "formfield.h"
#include "settingslabels.h"
#include "config/configdocument.h"
#include "fields.h"
#include <QtWidgets>

using namespace ConfigDocument;

ConfigForm::ConfigForm(QStringList &config, const QString &group, const QString &label, const QStringList &activeModules,
                       const DeviceCatalog &catalog,
                       QWidget *parent)
    : QWidget(parent)
{
    if (group == "LoadedModules") {
        auto *layout = new QVBoxLayout(this);
        loadedHeading = new QLabel;
        loadedList = new QListWidget;
        layout->addWidget(loadedHeading);
        layout->addWidget(loadedList, 1);
        setActiveModules(activeModules);
        return;
    }
    if (group == "Modules") {
        showModuleList(config);
        return;
    }
    auto *form = new QFormLayout(this);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->addRow(new QLabel(label));
    for (const auto &module : modules) {
        if (group != module.name)
            continue;
        QStringList listed = values(config, "module");
        listed.append(values(config, "module_app"));
        const bool configured = std::any_of(listed.begin(), listed.end(), [&module](const QString &name) {
            return QFileInfo(name).baseName() == module.name;
        });
        moduleName = group;
        moduleBuilt = module.built;
        moduleState = new QLabel;
        setActiveModules(activeModules);
        form->addRow(tr("运行状态"), moduleState);
        const auto notes = moduleNotes(group);
        if (!notes.purpose.isEmpty()) {
            auto *purpose = new QLabel(notes.purpose);
            auto *impact = new QLabel(notes.impact);
            purpose->setWordWrap(true);
            impact->setWordWrap(true);
            form->addRow(tr("模块用途"), purpose);
            form->addRow(tr("启用后的影响"), impact);
        }
        auto *enabled = new QCheckBox(tr("启动时加载"));
        enabled->setChecked(configured);
        form->addRow(enabled);
        connect(enabled, &QCheckBox::toggled, this, [&config, group, application = module.application](bool checked) {
            if (checked) {
                const QString key = application ? QStringLiteral("module_app") : QStringLiteral("module");
                auto list = values(config, key);
                list.append(group + ".so");
                setValues(config, key, list);
            } else {
                for (const QString &key : {QStringLiteral("module"), QStringLiteral("module_app")}) {
                    auto list = values(config, key);
                    list.removeIf([&group](const QString &name) { return QFileInfo(name).baseName() == group; });
                    setValues(config, key, list);
                }
            }
        });
        break;
    }
    int count = 0;
    if (group == "Video") {
        auto *help = new QLabel(tr("选择摄像头，或使用默认值自动查找本机摄像头。"
                                  "没有摄像头时仍可接收对方视频。"));
        help->setWordWrap(true);
        form->addRow(help);
    }
    auto addField = [&](const Field &field) {
        const QString key = QString::fromUtf8(field.key);
        QStringList current = values(config, key);
        const bool multiple = qstrcmp(field.kind, "apply") == 0;
        const QString first = multiple ? current.join(u'\n') : current.value(0);
        const QString hint = (key == "ring_aufile" || key == "hangup_aufile")
            ? tr("内置提示音") : QString::fromUtf8(field.example);
        configField(form, key, first, field.kind, field.choices, hint, catalog,
                  [&config, key, current, multiple](const QString &value) mutable {
            if (multiple) {
                current = value.split(u'\n', Qt::SkipEmptyParts);
            } else {
                if (current.isEmpty())
                    current.append(QString());
                current[0] = value;
            }
            auto replacement = current;
            replacement.removeAll(QString());
            setValues(config, key, replacement);
        });
        ++count;
    };

    const QStringList primary = group == "Audio" ? QStringList{"audio_source", "audio_player", "audio_alert", "ring_aufile", "hangup_aufile"}
                             : group == "Video" ? QStringList{"video_source", "video_size", "video_fps", "video_startup_keyframes"}
                             : group == "Media" ? QStringList{"video_startup_keyframes"}
                                                : QStringList{};
    if (group == "Audio") {
        auto *help = new QLabel(tr("铃声文件留空时使用内置提示音，填 none 可关闭对应声音。"));
        help->setWordWrap(true);
        form->addRow(help);
    }
    for (const auto &key : primary) {
        for (const auto &field : fields)
            if (key == field.key && (!qstrcmp(field.group, "Audio & Video")
                || (group == "Audio" && !qstrcmp(field.group, "menu"))))
                addField(field);
    }
    for (const auto &field : fields) {
        const QString key = QString::fromUtf8(field.key);
        const bool videoField = key.startsWith("video_") || key.startsWith("videnc_");
        const bool mediaGroup = group == "Video" || group == "Audio";
        if (mediaGroup ? (qstrcmp(field.group, "Audio & Video") || videoField != (group == "Video"))
                       : group != field.group)
            continue;
        if (primary.contains(key) || key == "module" || key == "module_app" || key == "module_tmp")
            continue;
        addField(field);
    }
    if (!count)
        form->addRow(new QLabel(tr("此模块没有独立配置项。")));
}

void ConfigForm::setActiveModules(const QStringList &activeModules)
{
    if (loadedList) {
        loadedHeading->setText(activeModules.isEmpty()
            ? tr("当前没有已加载的模块")
            : tr("SIP 引擎已加载 %1 个模块").arg(activeModules.size()));
        loadedList->clear();
        loadedList->addItems(activeModules);
    }
    if (moduleState) {
        moduleState->setText(activeModules.contains(moduleName) ? tr("已加载")
            : moduleBuilt ? tr("已编译，未加载") : tr("当前构建未包含此模块"));
    }
}

void ConfigForm::showModuleList(QStringList &config)
{
    auto *form = new QFormLayout(this);
    form->addRow(new QLabel(tr("模块加载顺序")));
    for (const QString key : {QStringLiteral("module"), QStringLiteral("module_app")}) {
        formField(form, fieldLabel(key), values(config, key).join(u'\n'), "apply", {}, {},
                  [&config, key](const QString &value) {
            setValues(config, key, value.split(u'\n', Qt::SkipEmptyParts));
        });
    }
    auto *note = new QLabel(tr("展开左侧分类可查看单个模块的配置。模块按列表顺序加载。Qt 客户端会跳过终端界面、GTK 和旧录音模块 sndfile。"));
    note->setWordWrap(true);
    form->addRow(note);
}
