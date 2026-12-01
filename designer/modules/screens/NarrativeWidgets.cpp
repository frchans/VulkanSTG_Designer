#include "modules/screens/NarrativeWidgets.hpp"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QDockWidget>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QTextEdit>
#include <QVBoxLayout>

#include <algorithm>

#include "framework/assets/AssetDatabase.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "vstg/data/ContentDatabase.hpp"

namespace vstg::designer
{
    namespace
    {
        const std::array<std::string, 5> &shippedLocales()
        {
            static const std::array<std::string, 5> locales{
                std::string(vstg::data::kLocales[0]), std::string(vstg::data::kLocales[1]),
                std::string(vstg::data::kLocales[2]), std::string(vstg::data::kLocales[3]),
                std::string(vstg::data::kLocales[4])
            };
            return locales;
        }

        QString entryLabel(const std::string &id, const vstg::data::LocalizedText &name,
                           const QString &locale)
        {
            const QString qid = QString::fromStdString(id);
            const QString localized = localizedText(name, locale);
            if (localized.isEmpty() || localized == qid) { return qid; }
            return QStringLiteral("%1 — %2").arg(qid, localized);
        }

        template<typename Map, typename NameGetter>
        QList<RefEntry> documentEntries(const Map &documents, const QString &locale,
                                        NameGetter getName)
        {
            QStringList ids;
            ids.reserve(static_cast<qsizetype>(documents.size()));
            for (const auto &entry: documents) { ids.append(QString::fromStdString(entry.first)); }
            ids.sort(Qt::CaseInsensitive);
            QList<RefEntry> entries;
            entries.reserve(ids.size());
            for (const QString &id: ids)
            {
                const auto it = documents.find(id.toStdString());
                if (it == documents.end()) { continue; }
                entries.append(RefEntry{id, entryLabel(id.toStdString(), getName(it->second), locale)});
            }
            return entries;
        }
    } // namespace

    // -----------------------------------------------------------------------------
    // Constants / conversions
    // -----------------------------------------------------------------------------

    QStringList contentLocales()
    {
        QStringList locales;
        for (const std::string &code: shippedLocales()) { locales.append(QString::fromStdString(code)); }
        return locales;
    }

    const std::array<std::string, 5> &contentLocaleCodes() { return shippedLocales(); }

    QString localizedText(const vstg::data::LocalizedText &text, const QString &locale)
    {
        return QString::fromStdString(text.resolve(locale.toStdString()));
    }

    QColor toQColor(const vstg::Color &color)
    {
        const auto clampChannel = [](float value) { return static_cast<double>(vstg::clamp(value, 0.0f, 1.0f)); };
        return QColor::fromRgbF(clampChannel(color.r), clampChannel(color.g), clampChannel(color.b),
                                clampChannel(color.a));
    }

    vstg::Color fromQColor(const QColor &color)
    {
        return vstg::Color(static_cast<float>(color.redF()), static_cast<float>(color.greenF()),
                           static_cast<float>(color.blueF()), static_cast<float>(color.alphaF()));
    }

    QString humanizeId(const QString &id)
    {
        QString result = id;
        result.replace(QLatin1Char('_'), QLatin1Char(' '));
        result.replace(QLatin1Char('-'), QLatin1Char(' '));
        bool startOfWord = true;
        for (qsizetype index = 0; index < result.size(); ++index)
        {
            if (result.at(index) == QLatin1Char(' '))
            {
                startOfWord = true;
                continue;
            }
            if (startOfWord)
            {
                result[index] = result.at(index).toUpper();
                startOfWord = false;
            }
        }
        return result;
    }

    QString localeDisplayName(LanguageManager &i18n, const QString &code)
    {
        static const QStringList codes = contentLocales();
        static const QStringList fallbacks{
            QStringLiteral("English"), QStringLiteral("简体中文"),
            QStringLiteral("繁體中文"), QStringLiteral("日本語"),
            QStringLiteral("한국어")
        };
        const qsizetype index = codes.indexOf(code);
        const QString fallback = index >= 0 ? fallbacks.at(index) : code;
        return i18n.translate("locale.name." + code, fallback);
    }

    QString localeShortName(const QString &code)
    {
        if (code == QLatin1String("en")) return QStringLiteral("EN");
        if (code == QLatin1String("zh-CN")) return QStringLiteral("简");
        if (code == QLatin1String("zh-TW")) return QStringLiteral("繁");
        if (code == QLatin1String("ja")) return QStringLiteral("日");
        if (code == QLatin1String("ko")) return QStringLiteral("한");
        return code;
    }

    // -----------------------------------------------------------------------------
    // LocalizedTextEditor
    // -----------------------------------------------------------------------------

    LocalizedTextEditor::LocalizedTextEditor(LanguageManager &i18n, Mode mode, QWidget *parent)
        : QWidget(parent), i18n_(&i18n), mode_(mode)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(2);

        tabs_ = new QTabWidget(this);
        tabs_->setObjectName(QStringLiteral("localizedTextTabs"));
        tabs_->setDocumentMode(true);
        tabs_->setUsesScrollButtons(true);
        tabs_->setTabBarAutoHide(false);
        layout->addWidget(tabs_);

        const QStringList locales = contentLocales();
        for (qsizetype index = 0; index < locales.size(); ++index)
        {
            const QString &code = locales.at(index);
            auto *page = new QWidget(tabs_);
            auto *pageLayout = new QVBoxLayout(page);
            pageLayout->setContentsMargins(4, 4, 4, 4);
            pageLayout->setSpacing(0);

            if (mode_ == Mode::MultiLine)
            {
                auto *editor = new QTextEdit(page);
                editor->setObjectName(QStringLiteral("localizedTextEdit_") + code);
                editor->setAcceptRichText(false);
                editor->setMinimumHeight(140);
                editor->setTabChangesFocus(true);
                pageLayout->addWidget(editor);
                texts_[static_cast<std::size_t>(index)] = editor;
                connect(editor, &QTextEdit::textChanged, this, [this]() { emitEdited(); });
            } else
            {
                auto *editor = new QLineEdit(page);
                editor->setObjectName(QStringLiteral("localizedTextEdit_") + code);
                editor->setClearButtonEnabled(true);
                pageLayout->addWidget(editor);
                lines_[static_cast<std::size_t>(index)] = editor;
                connect(editor, &QLineEdit::textEdited, this, [this](const QString &) { emitEdited(); });
            }
            tabs_->addTab(page, tabLabel(code));
            tabs_->setTabToolTip(tabs_->count() - 1, localeDisplayName(i18n, code));
        }
    }

    LocalizedTextEditor::~LocalizedTextEditor() = default;

    void LocalizedTextEditor::setValue(const vstg::data::LocalizedText &text)
    {
        updating_ = true;
        extras_.clear();
        const std::array<std::string, 5> &locales = contentLocaleCodes();
        for (qsizetype index = 0; index < static_cast<qsizetype>(locales.size()); ++index)
        {
            const std::string &code = locales[static_cast<std::size_t>(index)];
            const QString value = QString::fromStdString(text.get(code));
            if (lines_[static_cast<std::size_t>(index)] != nullptr)
            {
                const QSignalBlocker blocker(lines_[static_cast<std::size_t>(index)]);
                lines_[static_cast<std::size_t>(index)]->setText(value);
            } else if (texts_[static_cast<std::size_t>(index)] != nullptr)
            {
                const QSignalBlocker blocker(texts_[static_cast<std::size_t>(index)]);
                texts_[static_cast<std::size_t>(index)]->setPlainText(value);
            }
        }
        for (const auto &entry: text.byLocale)
        {
            const auto shipped = std::find(locales.begin(), locales.end(), entry.first);
            if (shipped == locales.end()) { extras_[entry.first] = entry.second; }
        }
        updating_ = false;
    }

    vstg::data::LocalizedText LocalizedTextEditor::value() const
    {
        vstg::data::LocalizedText result;
        for (const auto &entry: extras_) { if (!entry.second.empty()) { result.byLocale[entry.first] = entry.second; } }
        const std::array<std::string, 5> &locales = contentLocaleCodes();
        for (std::size_t index = 0; index < locales.size(); ++index)
        {
            QString text;
            if (lines_[index] != nullptr) { text = lines_[index]->text(); } else if (texts_[index] != nullptr)
            {
                text = texts_[index]->toPlainText();
            }
            if (!text.isEmpty()) { result.byLocale[locales[index]] = text.toStdString(); }
        }
        return result;
    }

    void LocalizedTextEditor::retranslate()
    {
        if (tabs_ == nullptr) { return; }
        const QStringList locales = contentLocales();
        for (qsizetype index = 0; index < locales.size() && index < tabs_->count(); ++index)
        {
            tabs_->setTabText(index, tabLabel(locales.at(index)));
            tabs_->setTabToolTip(index, localeDisplayName(*i18n_, locales.at(index)));
        }
    }

    void LocalizedTextEditor::setEditorHeight(int pixels)
    {
        for (QTextEdit *editor: texts_) { if (editor != nullptr) { editor->setMinimumHeight(pixels); } }
    }

    void LocalizedTextEditor::setActiveLocale(const QString &locale)
    {
        if (tabs_ == nullptr) { return; }
        const int index = contentLocales().indexOf(locale);
        if (index >= 0 && index < tabs_->count()) { tabs_->setCurrentIndex(index); }
    }

    void LocalizedTextEditor::focusEditor()
    {
        if (tabs_ == nullptr) { return; }
        QWidget *page = tabs_->currentWidget();
        if (page == nullptr) { return; }
        if (QWidget *child = page->focusWidget())
        {
            child->setFocus(Qt::OtherFocusReason);
            return;
        }
        tabs_->setFocus(Qt::OtherFocusReason);
    }

    void LocalizedTextEditor::emitEdited()
    {
        if (updating_) { return; }
        emit edited();
    }

    QString LocalizedTextEditor::tabLabel(const QString &code) const
    {
        if (mode_ == Mode::Compact) { return localeShortName(code); }
        return localeDisplayName(*i18n_, code);
    }

    // -----------------------------------------------------------------------------
    // Reference combos
    // -----------------------------------------------------------------------------

    QComboBox *makeReferenceCombo(QWidget *parent, const QList<RefEntry> &entries,
                                  const QString &current, const QString &emptyLabel)
    {
        auto *combo = new QComboBox(parent);
        combo->setObjectName(QStringLiteral("referenceCombo"));
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(12);
        combo->addItem(emptyLabel, QString());
        QStringList seen;
        seen.append(QString());
        for (const RefEntry &entry: entries)
        {
            if (entry.id.isEmpty() || seen.contains(entry.id)) { continue; }
            combo->addItem(entry.label.isEmpty() ? entry.id : entry.label, entry.id);
            seen.append(entry.id);
        }
        if (!current.isEmpty() && !seen.contains(current))
        {
            combo->addItem(current, current);
            seen.append(current);
        }
        const int index = combo->findData(current);
        combo->setCurrentIndex(index >= 0 ? index : 0);
        return combo;
    }

    QString referenceComboId(const QComboBox *combo)
    {
        if (combo == nullptr) { return {}; }
        return combo->currentData().toString();
    }

    QString textureComboValue(const QComboBox *combo)
    {
        if (combo == nullptr) { return {}; }
        const int index = combo->currentIndex();
        const QString text = combo->currentText();
        if (index >= 0 && combo->itemText(index) == text)
        {
            const QString data = combo->itemData(index).toString();
            if (!data.isEmpty()) { return data; }
            return index == 0 ? QString() : text;
        }
        return text;
    }

    QComboBox *makeTextureCombo(QWidget *parent, const QList<RefEntry> &textures,
                                const QString &current, const QString &emptyLabel)
    {
        QComboBox *combo = makeReferenceCombo(parent, textures, current, emptyLabel);
        combo->setEditable(true);
        if (!current.isEmpty()) { combo->setCurrentText(current); }
        return combo;
    }

    QList<RefEntry> backgroundEntries(const Project &project, const QString &locale)
    {
        return documentEntries(project.content().backgrounds(), locale,
                               [](const vstg::data::Background &doc) { return doc.name; });
    }

    QList<RefEntry> audioEntries(const Project &project, const QString &locale,
                                 const QList<vstg::data::AudioCategory> &categories,
                                 bool includeAllWhenEmpty)
    {
        QStringList ids;
        for (const auto &entry: project.content().audio()) { ids.append(QString::fromStdString(entry.first)); }
        ids.sort(Qt::CaseInsensitive);

        const auto matches = [&categories](vstg::data::AudioCategory category)
        {
            return categories.isEmpty() ||
                   std::find(categories.begin(), categories.end(), category) != categories.end();
        };

        QList<RefEntry> filtered;
        QList<RefEntry> everything;
        for (const QString &id: ids)
        {
            const auto it = project.content().audio().find(id.toStdString());
            if (it == project.content().audio().end()) { continue; }
            const vstg::data::AudioAsset &asset = it->second;
            const QString categoryName =
                    QString::fromStdString(std::string(vstg::data::toString(asset.category)));
            const QString label = QStringLiteral("%1 — %2").arg(
                id, localizedText(asset.title, locale));
            everything.append(RefEntry{id, QStringLiteral("%1 [%2]").arg(label, categoryName)});
            if (matches(asset.category)) { filtered.append(RefEntry{id, label}); }
        }
        if (filtered.isEmpty() && includeAllWhenEmpty) { return everything; }
        return filtered;
    }

    QList<RefEntry> fontEntries(const Project &project, const QString &locale)
    {
        return documentEntries(project.content().fonts(), locale,
                               [](const vstg::data::FontSpec &doc) { return doc.name; });
    }

    QList<RefEntry> textureEntries(AssetDatabase &assets)
    {
        QList<RefEntry> entries;
        const QStringList textures = assets.textures();
        entries.reserve(textures.size());
        for (const QString &path: textures) { entries.append(RefEntry{path, path}); }
        return entries;
    }

    QList<RefEntry> screenEntries(const Project &project, const QString &locale, int onlyKind)
    {
        const vstg::data::ContentDatabase &content = project.content();
        QList<RefEntry> entries;
        QStringList ids;
        ids.reserve(static_cast<qsizetype>(content.screens().size()));
        for (const auto &entry: content.screens()) { ids.append(QString::fromStdString(entry.first)); }
        ids.sort(Qt::CaseInsensitive);
        for (const QString &id: ids)
        {
            const auto it = content.screens().find(id.toStdString());
            if (it == content.screens().end()) { continue; }
            if (onlyKind >= 0 && static_cast<int>(it->second.kind) != onlyKind) { continue; }
            entries.append(
                RefEntry{id, entryLabel(id.toStdString(), it->second.title, locale)});
        }
        return entries;
    }

    QList<RefEntry> storyEntries(const Project &project, const QString &locale)
    {
        return documentEntries(project.content().stories(), locale,
                               [](const vstg::data::Story &doc) { return doc.title; });
    }

    QList<RefEntry> characterEntries(const Project &project, const QString &locale)
    {
        return documentEntries(project.content().characters(), locale,
                               [](const vstg::data::Character &doc) { return doc.name; });
    }

    const vstg::data::GameConfig *activeGameConfig(const Project &project)
    {
        const vstg::data::ContentDatabase &content = project.content();
        const vstg::data::GameManifest &manifest = content.manifest();
        if (!manifest.gameConfig.empty())
        {
            if (const vstg::data::GameConfig *config = content.findGameConfig(manifest.gameConfig)) { return config; }
        }
        if (!content.gameConfigIds().empty()) { return content.findGameConfig(content.gameConfigIds().front()); }
        return nullptr;
    }

    QSize canvasSize(const Project &project)
    {
        if (const vstg::data::GameConfig *config = activeGameConfig(project))
        {
            const vstg::data::ScreenLayoutMetrics metrics =
                    vstg::data::layoutMetrics(config->layout);
            if (metrics.canvasWidth > 0 && metrics.canvasHeight > 0)
            {
                return QSize(metrics.canvasWidth, metrics.canvasHeight);
            }
        }
        return playfieldSize(project);
    }

    vstg::data::GameScreenLayout activeScreenLayout(const Project &project)
    {
        if (const vstg::data::GameConfig *config = activeGameConfig(project)) { return config->layout; }
        return vstg::data::GameScreenLayout{};
    }

    QSize playfieldCanvasSize(const Project &project)
    {
        if (const vstg::data::GameConfig *config = activeGameConfig(project))
        {
            const vstg::data::ScreenLayoutMetrics metrics =
                    vstg::data::layoutMetrics(config->layout);
            if (metrics.playfield.w > 0.0f && metrics.playfield.h > 0.0f)
            {
                return QSize(static_cast<int>(metrics.playfield.w),
                             static_cast<int>(metrics.playfield.h));
            }
        }
        return playfieldSize(project);
    }

    float snapCoordinate(float value, bool coarse)
    {
        const float step = coarse ? 10.0f : 1.0f;
        return std::round(value / step) * step;
    }

    void raiseDockFor(QWidget *widget)
    {
        if (widget == nullptr) { return; }
        for (QWidget *parent = widget->parentWidget(); parent != nullptr;
             parent = parent->parentWidget())
        {
            if (auto *dock = qobject_cast<QDockWidget *>(parent))
            {
                dock->show();
                dock->raise();
                break;
            }
        }
        widget->setFocus(Qt::OtherFocusReason);
    }

    bool isTextEditingFocus()
    {
        QWidget *focus = QApplication::focusWidget();
        if (focus == nullptr) { return false; }
        return qobject_cast<QLineEdit *>(focus) != nullptr ||
               qobject_cast<QTextEdit *>(focus) != nullptr ||
               qobject_cast<QAbstractSpinBox *>(focus) != nullptr ||
               qobject_cast<QComboBox *>(focus) != nullptr;
    }

    SnapshotCommand::SnapshotCommand(const QString &text, std::function<void()> applyBefore,
                                     std::function<void()> applyAfter, QUndoCommand *parent)
        : QUndoCommand(text, parent),
          applyBefore_(std::move(applyBefore)),
          applyAfter_(std::move(applyAfter)) {}

    void SnapshotCommand::undo() { if (applyBefore_) { applyBefore_(); } }

    void SnapshotCommand::redo() { if (applyAfter_) { applyAfter_(); } }

    QSize playfieldSize(const Project &project)
    {
        int width = 960;
        int height = 720;
        const vstg::data::ContentDatabase &content = project.content();
        const vstg::data::GameManifest &manifest = content.manifest();
        if (manifest.logicalWidth > 0) width = manifest.logicalWidth;
        if (manifest.logicalHeight > 0) height = manifest.logicalHeight;
        const vstg::data::GameConfig *config = nullptr;
        if (!manifest.gameConfig.empty()) { config = content.findGameConfig(manifest.gameConfig); }
        if (config == nullptr && !content.gameConfigIds().empty())
        {
            config = content.findGameConfig(content.gameConfigIds().front());
        }
        if (config != nullptr)
        {
            if (config->logicalWidth > 0) width = config->logicalWidth;
            if (config->logicalHeight > 0) height = config->logicalHeight;
        }
        return QSize(width, height);
    }
} // namespace vstg::designer
