#include "modules/bullet/BulletDocumentPanel.hpp"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <array>

#include "modules/bullet/BulletEditorSupport.hpp"

namespace vstg::designer::bullet
{
    namespace
    {
        using vstg::data::DocumentType;

        // i18n keys/fallbacks for the five document types, in panel order.
        struct TypeInfo
        {
            DocumentType type;
            const char *key;
            const char *fallback;
        };

        constexpr std::array<TypeInfo, 5> kTypes{
            {
                {DocumentType::BulletShape, "bullet.type.shapes", "Shapes"},
                {DocumentType::BulletMotion, "bullet.type.motions", "Motions"},
                {DocumentType::Laser, "bullet.type.lasers", "Lasers"},
                {DocumentType::AdvancedBullet, "bullet.type.advancedBullets", "Advanced Bullets"},
                {DocumentType::SpellCard, "bullet.type.spellCards", "Spell Cards"},
            }
        };
    } // namespace

    BulletDocumentPanel::BulletDocumentPanel(BulletEditorHost &host, QWidget *parent)
        : QWidget(parent), host_(&host), ui_(std::make_unique<BulletUi>(host.i18n))
    {
        for (const TypeInfo &info: kTypes) { types_.append(info.type); }

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(6, 6, 6, 6);
        layout->setSpacing(4);

        auto *typeLabel = new QLabel(this);
        ui_->bind(typeLabel, "bullet.browser.type", "Document type");
        layout->addWidget(typeLabel);

        typeCombo_ = new QComboBox(this);
        typeCombo_->setObjectName(QStringLiteral("bulletTypeCombo"));
        QStringList typeKeys;
        QStringList typeFallbacks;
        for (const TypeInfo &info: kTypes)
        {
            typeKeys << QString::fromLatin1(info.key);
            typeFallbacks << QString::fromLatin1(info.fallback);
        }
        ui_->bindCombo(typeCombo_, typeKeys, typeFallbacks);
        layout->addWidget(typeCombo_);

        list_ = new QListWidget(this);
        list_->setObjectName(QStringLiteral("bulletDocumentList"));
        list_->setUniformItemSizes(true);
        list_->setAlternatingRowColors(true);
        layout->addWidget(list_, 1);

        auto *buttonRow = new QHBoxLayout();
        buttonRow->setContentsMargins(0, 0, 0, 0);
        buttonRow->setSpacing(4);
        newButton_ = new QPushButton(this);
        newButton_->setObjectName(QStringLiteral("bulletNewDocument"));
        ui_->bind(newButton_, "bullet.browser.new", "New");
        cloneButton_ = new QPushButton(this);
        cloneButton_->setObjectName(QStringLiteral("bulletCloneDocument"));
        ui_->bind(cloneButton_, "bullet.browser.clone", "Clone");
        deleteButton_ = new QPushButton(this);
        deleteButton_->setObjectName(QStringLiteral("bulletDeleteDocument"));
        ui_->bind(deleteButton_, "bullet.browser.delete", "Delete");
        buttonRow->addWidget(newButton_);
        buttonRow->addWidget(cloneButton_);
        buttonRow->addWidget(deleteButton_);
        layout->addLayout(buttonRow);

        connect(typeCombo_, &QComboBox::currentIndexChanged, this,
                &BulletDocumentPanel::onTypeChanged);
        connect(list_, &QListWidget::currentItemChanged, this,
                &BulletDocumentPanel::onCurrentItemChanged);
        connect(newButton_, &QPushButton::clicked, this, [this]() { emit createRequested(currentType()); });
        connect(cloneButton_, &QPushButton::clicked, this, [this]()
        {
            const QString id = currentId();
            if (!id.isEmpty()) emit cloneRequested(currentType(), id);
        });
        connect(deleteButton_, &QPushButton::clicked, this, [this]()
        {
            const QString id = currentId();
            if (!id.isEmpty()) emit deleteRequested(currentType(), id);
        });

        refresh();
    }

    BulletDocumentPanel::~BulletDocumentPanel() = default;

    QList<vstg::data::DocumentType> BulletDocumentPanel::documentTypes()
    {
        return {
            vstg::data::DocumentType::BulletShape, vstg::data::DocumentType::BulletMotion,
            vstg::data::DocumentType::Laser, vstg::data::DocumentType::AdvancedBullet,
            vstg::data::DocumentType::SpellCard
        };
    }

    void BulletDocumentPanel::refresh()
    {
        if (list_ == nullptr) return;
        const QString keepId = currentId();
        const DocumentType type = currentType();
        const std::vector<std::string> *ids = nullptr;
        vstg::data::ContentDatabase *content = host_ != nullptr ? host_->content() : nullptr;
        if (content != nullptr)
        {
            switch (type)
            {
                case DocumentType::BulletShape: ids = &content->shapeIds();
                    break;
                case DocumentType::BulletMotion: ids = &content->motionIds();
                    break;
                case DocumentType::Laser: ids = &content->laserIds();
                    break;
                case DocumentType::AdvancedBullet: ids = &content->advancedIds();
                    break;
                case DocumentType::SpellCard: ids = &content->spellCardIds();
                    break;
                default: break;
            }
        }

        const QSignalBlocker listBlocker(list_);
        suppressSignals_ = true;
        list_->clear();
        QString restoreId;
        if (ids == nullptr)
        {
            auto *item = new QListWidgetItem(
                host_->tr("bullet.browser.noProject",
                          "Open a project to author bullet documents."),
                list_);
            item->setFlags(Qt::NoItemFlags);
            item->setToolTip(item->text());
        } else
        {
            const QString locale =
                    host_->i18n != nullptr ? host_->i18n->locale() : QStringLiteral("en");
            for (const std::string &rawId: *ids)
            {
                const QString id = QString::fromStdString(rawId);
                QString label = id;
                if (host_->project != nullptr)
                {
                    const QString localized = host_->project->localizedName(type, id, locale);
                    if (!localized.isEmpty() && localized != id)
                    {
                        label = QStringLiteral("%1  (%2)").arg(localized, id);
                    }
                }
                auto *item = new QListWidgetItem(label, list_);
                item->setData(Qt::UserRole, id);
                item->setToolTip(id);
                if (id == keepId) restoreId = id;
            }
            if (restoreId.isEmpty() && list_->count() > 0)
            {
                restoreId = list_->item(0)->data(Qt::UserRole).toString();
            }
        }
        if (!restoreId.isEmpty())
        {
            for (int i = 0; i < list_->count(); ++i)
            {
                if (list_->item(i)->data(Qt::UserRole).toString() == restoreId)
                {
                    list_->setCurrentRow(i);
                    break;
                }
            }
        }
        suppressSignals_ = false;
        updateButtonState();
    }

    void BulletDocumentPanel::updateCurrentItemLabel()
    {
        if (list_ == nullptr || list_->currentItem() == nullptr) return;
        const QString id = currentId();
        if (id.isEmpty()) return;
        const DocumentType type = currentType();
        const QString locale = host_->i18n != nullptr ? host_->i18n->locale() : QStringLiteral("en");
        QString label = id;
        if (host_->project != nullptr)
        {
            const QString localized = host_->project->localizedName(type, id, locale);
            if (!localized.isEmpty() && localized != id) { label = QStringLiteral("%1  (%2)").arg(localized, id); }
        }
        if (list_->currentItem()->text() != label) { list_->currentItem()->setText(label); }
    }

    void BulletDocumentPanel::showDocument(vstg::data::DocumentType type, const QString &id)
    {
        const int index = types_.indexOf(type);
        if (index >= 0 && typeCombo_ != nullptr && typeCombo_->currentIndex() != index)
        {
            const QSignalBlocker blocker(typeCombo_);
            typeCombo_->setCurrentIndex(index);
        }
        {
            const QSignalBlocker blocker(list_);
            suppressSignals_ = true;
            refresh();
            if (list_ != nullptr)
            {
                list_->clearSelection();
                list_->setCurrentRow(-1);
                for (int i = 0; i < list_->count(); ++i)
                {
                    if (list_->item(i)->data(Qt::UserRole).toString() == id)
                    {
                        list_->setCurrentRow(i);
                        break;
                    }
                }
            }
            suppressSignals_ = false;
        }
        updateButtonState();
    }

    void BulletDocumentPanel::activateDocument(vstg::data::DocumentType type, const QString &id)
    {
        showDocument(type, id);
        emit documentActivated(type, id);
    }

    vstg::data::DocumentType BulletDocumentPanel::currentType() const
    {
        if (typeCombo_ == nullptr || typeCombo_->currentIndex() < 0 ||
            typeCombo_->currentIndex() >= types_.size()) { return vstg::data::DocumentType::BulletShape; }
        return types_.at(typeCombo_->currentIndex());
    }

    QString BulletDocumentPanel::currentId() const
    {
        if (list_ == nullptr || list_->currentItem() == nullptr) return {};
        return list_->currentItem()->data(Qt::UserRole).toString();
    }

    void BulletDocumentPanel::retranslate()
    {
        if (ui_ != nullptr) ui_->retranslate();
        refresh();
    }

    void BulletDocumentPanel::onTypeChanged(int index)
    {
        Q_UNUSED(index);
        if (suppressSignals_) return;
        refresh();
        const QString id = currentId();
        if (id.isEmpty()) { emit noDocumentActive(currentType()); } else { emit documentActivated(currentType(), id); }
    }

    void BulletDocumentPanel::onCurrentItemChanged(QListWidgetItem *current,
                                                   QListWidgetItem *previous)
    {
        Q_UNUSED(previous);
        updateButtonState();
        if (suppressSignals_ || current == nullptr) return;
        const QString id = current->data(Qt::UserRole).toString();
        if (id.isEmpty()) return;
        emit documentActivated(currentType(), id);
    }

    void BulletDocumentPanel::updateButtonState()
    {
        const bool projectOpen = host_ != nullptr && host_->projectOpen();
        const bool hasSelection = !currentId().isEmpty();
        if (newButton_ != nullptr) newButton_->setEnabled(projectOpen);
        if (cloneButton_ != nullptr) cloneButton_->setEnabled(projectOpen && hasSelection);
        if (deleteButton_ != nullptr) deleteButton_->setEnabled(projectOpen && hasSelection);
    }
} // namespace vstg::designer::bullet
