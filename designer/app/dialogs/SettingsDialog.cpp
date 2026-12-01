#include "app/dialogs/SettingsDialog.hpp"

#include <QDialogButtonBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "app/dialogs/DialogSupport.hpp"
#include "app/dialogs/SettingsPanel.hpp"
#include "framework/i18n/LanguageManager.hpp"

namespace vstg::designer
{
    namespace
    {
        // Dialog helpers live in vstg::designer::dialogs (DialogSupport.hpp).
        using namespace dialogs;
    } // namespace

    namespace
    {
        // Geometry and the remembered tab are stored in the same module state; the
        // panel owns the "tab" key, the dialog owns the window geometry keys.
        constexpr const char *kGeometryModuleId = "settings";
    } // namespace

    SettingsDialog::SettingsDialog(EditorSettings &settings, LanguageManager &i18n,
                                   ThemeManager &theme, CanvasManager *canvas, QWidget *parent,
                                   ShortcutManager *shortcuts)
        : QDialog(parent),
          settings_(settings),
          i18n_(i18n)
    {
        setObjectName(QStringLiteral("settingsDialog"));
        setModal(true);
        buildUi(theme, canvas, shortcuts);
        restoreDialogGeometry(*this, &settings_, QString::fromLatin1(kGeometryModuleId));
        retranslateWindowTitle();

        connect(&i18n_, &LanguageManager::localeChanged, this,
                [this] { retranslateWindowTitle(); });
        connect(this, &QDialog::finished, this, [this] { saveDialogState(); });
    }

    SettingsDialog::~SettingsDialog() = default;

    void SettingsDialog::buildUi(ThemeManager &theme, CanvasManager *canvas,
                                 ShortcutManager *shortcuts)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(14, 12, 14, 12);
        layout->setSpacing(10);

        // All tab content and apply/cancel staging lives in the reusable panel; the
        // dialog only supplies the commit buttons around it.
        panel_ = new SettingsPanel(settings_, i18n_, theme, canvas, this, shortcuts);
        layout->addWidget(panel_, 1);

        auto *buttonBox = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);
        connect(buttonBox, &QDialogButtonBox::accepted, this, [this]
        {
            panel_->apply();
            accept();
        });
        connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
        if (QPushButton *applyButton = buttonBox->button(QDialogButtonBox::Apply))
        {
            connect(applyButton, &QPushButton::clicked, this, [this] { panel_->apply(); });
        }
        layout->addWidget(buttonBox);

        connect(panel_, &SettingsPanel::settingsApplied, this, &SettingsDialog::settingsApplied);

        // The standalone window keeps its historical default size; the panel itself
        // is sized to fit the launcher's narrower settings tab.
        setMinimumSize(660, 500);
        resize(780, 580);
    }

    void SettingsDialog::retranslateWindowTitle()
    {
        setWindowTitle(translatedText(i18n_, "dialog.settings.title", "Settings"));
    }

    void SettingsDialog::saveDialogState()
    {
        saveDialogGeometry(*this, &settings_, QString::fromLatin1(kGeometryModuleId));
    }
} // namespace vstg::designer
