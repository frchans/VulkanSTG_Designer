#include "app/LauncherWindow.hpp"

#include <QApplication>
#include <QAbstractButton>
#include <QButtonGroup>
#include <QClipboard>
#include <QCloseEvent>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDir>
#include <QEnterEvent>
#include <QFileInfo>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QInputDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QSvgRenderer>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

#include "app/DesignerApplication.hpp"
#include "app/dialogs/HelpCenter.hpp"
#include "app/dialogs/SettingsPanel.hpp"
#include "app/MainWindow.hpp"
#include "framework/i18n/LanguageManager.hpp"
#include "framework/project/Project.hpp"
#include "framework/project/ProjectFolder.hpp"
#include "framework/settings/EditorSettings.hpp"
#include "framework/theme/ThemeManager.hpp"
#include "framework/widgets/PathActions.hpp"

namespace vstg::designer
{
    namespace
    {
        // The launcher window size requested by the product design: a 3:2
        // window (960x640), wide enough to show project paths and their metadata
        // without heavy eliding at the default font size.
        constexpr int kWindowWidth = 960;
        constexpr int kWindowHeight = 640;
        static_assert(kWindowWidth * 2 == kWindowHeight * 3, "launcher window must be 3:2");

        // The window grew from the original 768-px-wide launcher. Its left edge
        // keeps the position that 768-wide window had when centered, so the
        // widened window grows to the right and every existing element (sidebar,
        // page margins, buttons) keeps its place on screen.
        constexpr int kWindowAnchorWidth = 768;
        constexpr int kSidebarWidth = 200;
        constexpr int kRowHeight = 66;
        constexpr int kLogoSize = 38;

        // Icon resource paths used by the launcher (all monochrome line art, tinted
        // at runtime to the active theme).
        constexpr const char *kProjectsIcon = ":/icons/launcher-projects.svg";
        constexpr const char *kSettingsIcon = ":/icons/launcher-settings.svg";
        constexpr const char *kAboutIcon = ":/icons/launcher-about.svg";
        constexpr const char *kNewProjectIcon = ":/icons/launcher-new.svg";
        constexpr const char *kOpenProjectIcon = ":/icons/launcher-open.svg";
        constexpr const char *kMoreIcon = ":/icons/launcher-more.svg";

        // "Delete Project" shortcut: Command+Delete on macOS (the main Delete key
        // reports Qt::Key_Backspace) and Ctrl+D on Windows and Linux. Qt maps
        // Qt::CTRL to the Command key on macOS, so one modifier covers both.
        QKeySequence projectDeleteShortcut()
        {
#ifdef Q_OS_MACOS
            return QKeySequence(Qt::CTRL | Qt::Key_Backspace);
#else
            return QKeySequence(Qt::CTRL | Qt::Key_D);
#endif
        }

        // Renders one SVG resource into a monochrome QIcon (line icons are tinted
        // with a source-in composition so a single resource works for both themes
        // and for every state colour). The SVG is rendered into the full device
        // rect first; the device pixel ratio is applied afterwards so the artwork is
        // never clipped to a quarter of the pixmap.
        QIcon tintedSvgIcon(const QString &resource, const QColor &color, int size = 18)
        {
            QSvgRenderer renderer(resource);
            if (!renderer.isValid()) { return QIcon(resource); }
            constexpr int kScale = 2; // render at 2x for high-DPI screens
            const int pixels = size * kScale;
            QPixmap pixmap(pixels, pixels);
            pixmap.fill(Qt::transparent);
            {
                QPainter painter(&pixmap);
                renderer.render(&painter, QRectF(0.0, 0.0, pixels, pixels));
            }
            {
                QPainter painter(&pixmap);
                painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
                painter.fillRect(QRect(0, 0, pixels, pixels), color);
            }
            pixmap.setDevicePixelRatio(kScale);
            return QIcon(pixmap);
        }

        void repolish(QWidget *widget)
        {
            if (widget == nullptr || widget->style() == nullptr) { return; }
            widget->style()->unpolish(widget);
            widget->style()->polish(widget);
            widget->update();
        }

        // Two-letter monogram for the project badge, derived from the display name.
        QString projectInitials(const QString &name)
        {
            QString initials;
            bool newWord = true;
            for (const QChar character: name)
            {
                if (!character.isLetterOrNumber())
                {
                    newWord = true;
                    continue;
                }
                if (!newWord) { continue; }
                initials.append(character.toUpper());
                newWord = false;
                if (initials.size() >= 2) { break; }
            }
            return initials.isEmpty() ? QStringLiteral("?") : initials;
        }

        // Stable, muted badge colour per project folder (same project => same hue).
        QColor projectBadgeColor(const QString &path, bool lightTheme)
        {
            const uint hash = ::qHash(path);
            const int hue = static_cast<int>(hash % 360u);
            return lightTheme ? QColor::fromHsv(hue, 145, 152) : QColor::fromHsv(hue, 120, 122);
        }

        // Elided single-line label: project paths are long and must never widen the
        // row (the full path stays available as a tooltip).
        class ElidedLabel final : public QLabel
        {
        public:
            explicit ElidedLabel(QWidget *parent = nullptr) : QLabel(parent)
            {
                setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            }

            void setFullText(const QString &text)
            {
                fullText_ = text;
                setToolTip(text);
                update();
            }

            void setElideMode(Qt::TextElideMode mode)
            {
                elideMode_ = mode;
                update();
            }

        protected:
            void paintEvent(QPaintEvent *) override
            {
                QPainter painter(this);
                painter.setPen(palette().color(foregroundRole()));
                const QFontMetrics metrics(font());
                const QString elided = metrics.elidedText(fullText_, elideMode_, width());
                painter.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter, elided);
            }

        private:
            QString fullText_;
            Qt::TextElideMode elideMode_{Qt::ElideMiddle};
        };

        // One recent-project entry: badge, name/path/metadata and the three-dot
        // context menu button. The row is intentionally a plain QWidget subclass
        // (no moc needed) with std::function callbacks to the launcher.
        class ProjectRow final : public QWidget
        {
        public:
            ProjectRow(const ProjectSummary &summary, const QString &metaText,
                       const QString &moreTooltip, bool lightTheme, QWidget *parent)
                : QWidget(parent), path_(summary.rootPath), name_(summary.name)
            {
                setObjectName(QStringLiteral("launcherProjectRow"));
                setAttribute(Qt::WA_Hover, true);
                setCursor(Qt::PointingHandCursor);
                setFocusPolicy(Qt::StrongFocus);
                setMinimumHeight(kRowHeight);
                setProperty("selected", false);
                setProperty("hovered", false);
                // Custom-painted labels do not expose their text to accessibility; the
                // row and its labels carry explicit accessible names instead.
                setAccessibleName(summary.name);
                setAccessibleDescription(QDir::toNativeSeparators(summary.rootPath));
                setToolTip(summary.rootPath);

                auto *layout = new QHBoxLayout(this);
                layout->setContentsMargins(10, 8, 8, 8);
                layout->setSpacing(12);

                logo_ = new QLabel(this);
                logo_->setObjectName(QStringLiteral("launcherProjectLogo"));
                logo_->setFixedSize(kLogoSize, kLogoSize);
                logo_->setAlignment(Qt::AlignCenter);
                logo_->setText(projectInitials(summary.name));
                layout->addWidget(logo_, 0, Qt::AlignVCenter);

                auto *textColumn = new QVBoxLayout();
                textColumn->setContentsMargins(0, 0, 0, 0);
                textColumn->setSpacing(1);
                // All three lines are elided: a long project name/id must never widen
                // the row (which would push the context-menu button outside the
                // visible area of the scrolling list).
                nameLabel_ = new ElidedLabel(this);
                nameLabel_->setObjectName(QStringLiteral("launcherProjectName"));
                nameLabel_->setFullText(summary.name);
                nameLabel_->setAccessibleName(summary.name);
                pathLabel_ = new ElidedLabel(this);
                pathLabel_->setObjectName(QStringLiteral("launcherProjectPath"));
                pathLabel_->setFullText(QDir::toNativeSeparators(summary.rootPath));
                pathLabel_->setAccessibleName(QDir::toNativeSeparators(summary.rootPath));
                metaLabel_ = new ElidedLabel(this);
                metaLabel_->setObjectName(QStringLiteral("launcherProjectMeta"));
                metaLabel_->setElideMode(Qt::ElideRight);
                metaLabel_->setFullText(metaText);
                metaLabel_->setAccessibleName(metaText);
                textColumn->addWidget(nameLabel_);
                textColumn->addWidget(pathLabel_);
                textColumn->addWidget(metaLabel_);
                layout->addLayout(textColumn, 1);

                moreButton_ = new QToolButton(this);
                moreButton_->setObjectName(QStringLiteral("launcherMoreButton"));
                moreButton_->setAutoRaise(true);
                moreButton_->setCursor(Qt::PointingHandCursor);
                moreButton_->setIconSize(QSize(18, 18));
                moreButton_->setFixedSize(28, 26);
                moreButton_->setToolTip(moreTooltip);
                moreButton_->setAccessibleName(moreTooltip);
                layout->addWidget(moreButton_, 0, Qt::AlignTop);
                QObject::connect(moreButton_, &QToolButton::clicked, this, [this]()
                {
                    if (moreRequested == nullptr) { return; }
                    moreRequested(moreButton_->mapToGlobal(
                        QPoint(moreButton_->width(), moreButton_->height())));
                });

                applyTheme(lightTheme);
            }

            [[nodiscard]] QString projectPath() const { return path_; }

            [[nodiscard]] QString projectName() const { return name_; }

            void setSelected(bool selected)
            {
                if (selected_ == selected) { return; }
                selected_ = selected;
                setProperty("selected", selected);
                repolish(this);
            }

            [[nodiscard]] bool isSelected() const { return selected_; }

            void applyTheme(bool lightTheme)
            {
                logo_->setStyleSheet(QStringLiteral(
                                         "background-color: %1; border-radius: 9px; color: #ffffff;"
                                         " font-weight: 700;")
                                         .arg(projectBadgeColor(path_, lightTheme).name()));
                const QColor detail =
                        lightTheme ? QColor(0x6b, 0x6d, 0x73) : QColor(0x9a, 0x9c, 0xa3);
                moreButton_->setIcon(tintedSvgIcon(QString::fromLatin1(kMoreIcon), detail, 18));
            }

            std::function<void()> openRequested;
            std::function<void()> selectRequested;
            std::function<void(const QPoint &)> moreRequested;

        protected:
            void mousePressEvent(QMouseEvent *event) override
            {
                if (event->button() == Qt::LeftButton && selectRequested != nullptr)
                {
                    selectRequested();
                }
                QWidget::mousePressEvent(event);
            }

            void mouseDoubleClickEvent(QMouseEvent *event) override
            {
                if (event->button() == Qt::LeftButton && openRequested != nullptr)
                {
                    openRequested();
                }
            }

            void contextMenuEvent(QContextMenuEvent *event) override
            {
                if (moreRequested != nullptr) { moreRequested(event->globalPos()); }
            }

            void enterEvent(QEnterEvent *event) override
            {
                setProperty("hovered", true);
                repolish(this);
                QWidget::enterEvent(event);
            }

            void leaveEvent(QEvent *event) override
            {
                setProperty("hovered", false);
                repolish(this);
                QWidget::leaveEvent(event);
            }

            void keyPressEvent(QKeyEvent *event) override
            {
                if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) &&
                    openRequested != nullptr)
                {
                    openRequested();
                    return;
                }
                QWidget::keyPressEvent(event);
            }

            void focusInEvent(QFocusEvent *event) override
            {
                // Tab focus follows the highlighted row, so the Delete Project
                // shortcut always acts on the row the user is looking at.
                if (selectRequested != nullptr) { selectRequested(); }
                QWidget::focusInEvent(event);
            }

        private:
            QString path_{};
            QString name_{};
            QLabel *logo_{nullptr};
            ElidedLabel *nameLabel_{nullptr};
            ElidedLabel *pathLabel_{nullptr};
            ElidedLabel *metaLabel_{nullptr};
            QToolButton *moreButton_{nullptr};
            bool selected_{false};
        };

        // The launcher is a fixed-size window; every page uses this margin so the
        // three pages optically line up with the project list.
        QVBoxLayout *pageLayout(QWidget *page)
        {
            auto *layout = new QVBoxLayout(page);
            layout->setContentsMargins(24, 18, 24, 18);
            layout->setSpacing(12);
            return layout;
        }
    } // namespace

    LauncherWindow::LauncherWindow(DesignerApplication &app, QWidget *parent)
        : QWidget(parent), app_(app)
    {
        setObjectName(QStringLiteral("launcherWindow"));
        setWindowTitle(tr("VulkanSTG Designer"));
        setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));
        setFixedSize(kWindowWidth, kWindowHeight);
        setWindowFlag(Qt::WindowContextHelpButtonHint, false);
        buildUi();
        retranslate();

        // A bounded navigation shortcut set for the launcher itself.
        auto *newShortcut = new QShortcut(QKeySequence::New, this);
        QObject::connect(newShortcut, &QShortcut::activated, this,
                         [this]() { app_.newProject(this); });
        auto *openShortcut = new QShortcut(QKeySequence::Open, this);
        QObject::connect(openShortcut, &QShortcut::activated, this,
                         [this]() { app_.openProjectDialog(this); });
        // Delete the selected project from disk (confirmation follows). The
        // shortcut is kept disabled while a text input has focus so the platform
        // text-editing shortcut in the search field keeps working.
        deleteShortcut_ = new QShortcut(projectDeleteShortcut(), this);
        deleteShortcut_->setContext(Qt::WindowShortcut);
        QObject::connect(deleteShortcut_, &QShortcut::activated, this,
                         [this]() { deleteProject(selectedPath_); });
        QObject::connect(qApp, &QApplication::focusChanged, this,
                         [this](QWidget *, QWidget *) { updateDeleteShortcutState(); });
        updateDeleteShortcutState();

        QObject::connect(&app_.theme(), &ThemeManager::themeChanged, this, [this]()
        {
            updateNavIcons();
            updateRowIcons();
        });
    }

    LauncherWindow::~LauncherWindow() = default;

    void LauncherWindow::buildUi()
    {
        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);

        sidebar_ = buildSidebar(this);
        layout->addWidget(sidebar_);

        pages_ = new QStackedWidget(this);
        pages_->setObjectName(QStringLiteral("launcherPages"));
        projectsPage_ = buildProjectsPage(pages_);
        settingsPage_ = buildSettingsPage(pages_);
        aboutPage_ = buildAboutPage(pages_);
        pages_->addWidget(projectsPage_);
        pages_->addWidget(settingsPage_);
        pages_->addWidget(aboutPage_);
        layout->addWidget(pages_, 1);

        switchPage(ProjectsPage);
        updateNavIcons();
    }

    QWidget *LauncherWindow::buildSidebar(QWidget *parent)
    {
        auto *sidebar = new QWidget(parent);
        sidebar->setObjectName(QStringLiteral("launcherSidebar"));
        sidebar->setFixedWidth(kSidebarWidth);

        auto *layout = new QVBoxLayout(sidebar);
        layout->setContentsMargins(10, 16, 10, 12);
        layout->setSpacing(4);

        auto *brandRow = new QHBoxLayout();
        brandRow->setContentsMargins(4, 0, 0, 0);
        brandRow->setSpacing(10);
        brandLogo_ = new QLabel(sidebar);
        brandLogo_->setObjectName(QStringLiteral("launcherBrandLogo"));
        brandLogo_->setPixmap(QIcon(QStringLiteral(":/icons/app.png")).pixmap(34, 34));
        brandLogo_->setFixedSize(36, 36);
        brandLogo_->setScaledContents(true);
        auto *brandColumn = new QVBoxLayout();
        brandColumn->setContentsMargins(0, 0, 0, 0);
        brandColumn->setSpacing(0);
        brandName_ = new QLabel(sidebar);
        brandName_->setObjectName(QStringLiteral("launcherBrandName"));
        brandVersion_ = new QLabel(sidebar);
        brandVersion_->setObjectName(QStringLiteral("launcherBrandVersion"));
        brandColumn->addWidget(brandName_);
        brandColumn->addWidget(brandVersion_);
        brandRow->addWidget(brandLogo_);
        brandRow->addLayout(brandColumn, 1);
        layout->addLayout(brandRow);
        layout->addSpacing(20);

        navContainer_ = new QWidget(sidebar);
        navContainer_->setObjectName(QStringLiteral("launcherNav"));
        auto *navLayout = new QVBoxLayout(navContainer_);
        navLayout->setContentsMargins(0, 0, 0, 0);
        navLayout->setSpacing(2);

        const auto createNavButton = [sidebar](const char *name) -> QToolButton *
        {
            auto *button = new QToolButton(sidebar);
            button->setObjectName(QString::fromLatin1(name));
            button->setCheckable(true);
            button->setAutoRaise(true);
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            button->setIconSize(QSize(20, 20));
            button->setCursor(Qt::PointingHandCursor);
            button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            button->setMinimumHeight(34);
            return button;
        };
        projectsNav_ = createNavButton("launcherNavProjects");
        settingsNav_ = createNavButton("launcherNavSettings");
        aboutNav_ = createNavButton("launcherNavAbout");
        navLayout->addWidget(projectsNav_);
        navLayout->addWidget(settingsNav_);
        navLayout->addWidget(aboutNav_);
        layout->addWidget(navContainer_);
        layout->addStretch(1);

        navGroup_ = new QButtonGroup(this);
        navGroup_->setExclusive(true);
        navGroup_->addButton(projectsNav_, ProjectsPage);
        navGroup_->addButton(settingsNav_, SettingsPage);
        navGroup_->addButton(aboutNav_, AboutPage);
        QObject::connect(navGroup_, &QButtonGroup::idClicked, this, &LauncherWindow::switchPage);
        projectsNav_->setChecked(true);

        return sidebar;
    }

    QWidget *LauncherWindow::buildProjectsPage(QWidget *parent)
    {
        auto *page = new QWidget(parent);
        page->setObjectName(QStringLiteral("launcherProjectsPage"));
        auto *layout = pageLayout(page);

        auto *topBar = new QHBoxLayout();
        topBar->setContentsMargins(0, 0, 0, 0);
        topBar->setSpacing(8);
        newProjectButton_ = new QPushButton(page);
        newProjectButton_->setObjectName(QStringLiteral("launcherNewProject"));
        newProjectButton_->setCursor(Qt::PointingHandCursor);
        newProjectButton_->setMinimumHeight(32);
        openProjectButton_ = new QPushButton(page);
        openProjectButton_->setObjectName(QStringLiteral("launcherOpenProject"));
        openProjectButton_->setCursor(Qt::PointingHandCursor);
        openProjectButton_->setMinimumHeight(32);
        topBar->addWidget(newProjectButton_);
        topBar->addWidget(openProjectButton_);
        topBar->addStretch(1);
        layout->addLayout(topBar);

        searchEdit_ = new QLineEdit(page);
        searchEdit_->setObjectName(QStringLiteral("launcherProjectSearch"));
        searchEdit_->setClearButtonEnabled(true);
        searchEdit_->setMinimumHeight(30);
        layout->addWidget(searchEdit_);

        projectScroll_ = new QScrollArea(page);
        projectScroll_->setObjectName(QStringLiteral("launcherProjectScroll"));
        projectScroll_->setWidgetResizable(true);
        projectScroll_->setFrameShape(QFrame::NoFrame);
        projectScroll_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        projectList_ = new QWidget(projectScroll_);
        projectList_->setObjectName(QStringLiteral("launcherProjectList"));
        projectList_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
        projectListLayout_ = new QVBoxLayout(projectList_);
        projectListLayout_->setContentsMargins(0, 0, 0, 0);
        projectListLayout_->setSpacing(4);
        emptyLabel_ = new QLabel(projectList_);
        emptyLabel_->setObjectName(QStringLiteral("launcherProjectEmpty"));
        emptyLabel_->setWordWrap(true);
        emptyLabel_->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
        emptyLabel_->setContentsMargins(24, 48, 24, 24);
        projectListLayout_->addWidget(emptyLabel_);
        projectListLayout_->addStretch(1);
        projectScroll_->setWidget(projectList_);
        layout->addWidget(projectScroll_, 1);

        QObject::connect(newProjectButton_, &QPushButton::clicked, this,
                         [this]() { app_.newProject(this); });
        QObject::connect(openProjectButton_, &QPushButton::clicked, this,
                         [this]() { app_.openProjectDialog(this); });
        QObject::connect(searchEdit_, &QLineEdit::textChanged, this,
                         [this](const QString &text) { applyProjectFilter(text); });

        return page;
    }

    QWidget *LauncherWindow::buildSettingsPage(QWidget *parent)
    {
        auto *page = new QWidget(parent);
        page->setObjectName(QStringLiteral("launcherSettingsPage"));
        auto *layout = pageLayout(page);
        layout->setSpacing(10);

        auto *scroll = new QScrollArea(page);
        scroll->setObjectName(QStringLiteral("launcherSettingsScroll"));
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        settingsPanel_ = new SettingsPanel(app_.settings(), app_.i18n(), app_.theme(),
                                           &app_.canvas(), scroll, &app_.shortcuts());
        settingsPanel_->setObjectName(QStringLiteral("launcherSettingsPanel"));
        scroll->setWidget(settingsPanel_);
        layout->addWidget(scroll, 1);

        auto *bottomRow = new QHBoxLayout();
        bottomRow->setContentsMargins(0, 0, 0, 0);
        bottomRow->setSpacing(12);
        settingsStatusLabel_ = new QLabel(page);
        settingsStatusLabel_->setObjectName(QStringLiteral("launcherSettingsStatus"));
        settingsApplyButton_ = new QPushButton(page);
        settingsApplyButton_->setObjectName(QStringLiteral("launcherSettingsApply"));
        settingsApplyButton_->setCursor(Qt::PointingHandCursor);
        settingsApplyButton_->setMinimumHeight(30);
        bottomRow->addWidget(settingsStatusLabel_, 1);
        bottomRow->addWidget(settingsApplyButton_);
        layout->addLayout(bottomRow);

        QObject::connect(settingsApplyButton_, &QPushButton::clicked, this, [this]()
        {
            settingsPanel_->apply();
            settingsStatusLabel_->setText(
                app_.i18n().translate("Settings applied.", "Settings applied."));
            QTimer::singleShot(4000, settingsStatusLabel_, [this]()
            {
                if (settingsStatusLabel_ != nullptr) { settingsStatusLabel_->clear(); }
            });
            // Applying the canvas/build settings may refresh dependent UI.
            if (MainWindow *window = app_.window(); window != nullptr) { window->retranslate(); }
        });
        return page;
    }

    QWidget *LauncherWindow::buildAboutPage(QWidget *parent)
    {
        auto *page = new QWidget(parent);
        page->setObjectName(QStringLiteral("launcherAboutPage"));
        auto *layout = new QVBoxLayout(page);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        helpCenter_ = new HelpCenter(app_.i18n(), &app_.canvas(), page);
        helpCenter_->setObjectName(QStringLiteral("launcherHelpCenter"));
        layout->addWidget(helpCenter_);
        return page;
    }

    void LauncherWindow::switchPage(int page)
    {
        if (pages_ == nullptr) { return; }
        pages_->setCurrentIndex(page);
        if (navGroup_ != nullptr)
        {
            QAbstractButton *button = navGroup_->button(page);
            if (button != nullptr && !button->isChecked())
            {
                const QSignalBlocker blocker(navGroup_);
                button->setChecked(true);
            }
        }
        switch (page)
        {
            case SettingsPage:
                if (settingsPanel_ != nullptr)
                {
                    settingsPanel_->reload();
                    settingsPanel_->retranslate();
                }
                if (settingsStatusLabel_ != nullptr) { settingsStatusLabel_->clear(); }
                break;
            case AboutPage:
                if (helpCenter_ != nullptr) { helpCenter_->retranslate(); }
                break;
            case ProjectsPage:
            default:
                refreshProjects();
                break;
        }
        // The checked navigation entry uses the accent colour for its line icon.
        updateNavIcons();
        updateDeleteShortcutState();
    }

    void LauncherWindow::retranslate()
    {
        setWindowTitle(tr("VulkanSTG Designer"));
        if (brandName_ != nullptr)
        {
            brandName_->setText(app_.i18n().translate("VulkanSTG Designer", "VulkanSTG Designer"));
        }
        if (brandVersion_ != nullptr)
        {
            brandVersion_->setText(tr("Version %1").arg(QApplication::applicationVersion()));
        }
        if (projectsNav_ != nullptr)
        {
            projectsNav_->setText(app_.i18n().translate("Projects", "Projects"));
            settingsNav_->setText(app_.i18n().translate("Settings", "Settings"));
            aboutNav_->setText(app_.i18n().translate("About", "About"));
            projectsNav_->setToolTip(projectsNav_->text());
            settingsNav_->setToolTip(settingsNav_->text());
            aboutNav_->setToolTip(aboutNav_->text());
        }
        if (newProjectButton_ != nullptr)
        {
            newProjectButton_->setText(tr("New Project"));
            newProjectButton_->setIcon(
                tintedSvgIcon(QString::fromLatin1(kNewProjectIcon),
                              app_.theme().color(ThemeColorRole::Text), 16));
            openProjectButton_->setText(tr("Open Project"));
            openProjectButton_->setIcon(
                tintedSvgIcon(QString::fromLatin1(kOpenProjectIcon),
                              app_.theme().color(ThemeColorRole::Text), 16));
        }
        if (searchEdit_ != nullptr) { searchEdit_->setPlaceholderText(tr("Search projects")); }
        if (settingsApplyButton_ != nullptr)
        {
            settingsApplyButton_->setText(tr("Apply"));
            settingsApplyButton_->setToolTip(
                tr("Apply the staged settings changes. Language and theme are applied "
                   "immediately."));
        }
        if (settingsPanel_ != nullptr) { settingsPanel_->retranslate(); }
        if (helpCenter_ != nullptr) { helpCenter_->retranslate(); }
        // Rebuild the rows: their metadata line and tooltips are localized.
        rebuildProjectRows();
    }

    void LauncherWindow::refreshProjects() { rebuildProjectRows(); }

    void LauncherWindow::showPage(const QString &pageId)
    {
        if (pageId == QStringLiteral("settings")) { switchPage(SettingsPage); } else if (
            pageId == QStringLiteral("about"))
        {
            switchPage(AboutPage);
        } else if (pageId == QStringLiteral("projects")) { switchPage(ProjectsPage); }
    }

    void LauncherWindow::rebuildProjectRows()
    {
        if (projectListLayout_ == nullptr) { return; }
        // Drop the previous rows only: the empty-state label (last-but-one) and the
        // trailing stretch stay in the layout, so removing by index would risk
        // deleting the label instead.
        for (QWidget *row: rows_)
        {
            projectListLayout_->removeWidget(row);
            row->deleteLater();
        }
        rows_.clear();

        const QString previousSelection = selectedPath_;
        selectedPath_.clear();
        const bool lightTheme = app_.theme().theme() == QStringLiteral("light");
        const QString locale = app_.i18n().locale();
        const QStringList recent = app_.settings().recentProjects();
        for (const QString &path: recent)
        {
            const ProjectSummary summary = Project::summarize(path, locale);
            if (!summary.valid) { continue; }
            QStringList metaParts;
            if (!summary.engineVersion.isEmpty())
            {
                metaParts.append(tr("Engine %1").arg(summary.engineVersion));
            }
            if (summary.lastModified.isValid())
            {
                metaParts.append(tr("Last modified: %1")
                    .arg(summary.lastModified.toString(QStringLiteral("yyyy/MM/dd HH:mm"))));
            }
            const QString meta = metaParts.join(QStringLiteral("   \u00b7   "));
            auto *row = new ProjectRow(summary, meta, tr("Project actions"),
                                       lightTheme, projectList_);
            row->selectRequested = [this, path]()
            {
                selectedPath_ = path;
                updateRowSelection();
            };
            row->openRequested = [this, path]() { openProject(path); };
            row->moreRequested = [this, path](const QPoint &globalPos)
            {
                showProjectMenu(path, globalPos);
            };
            // Rows live before the empty-state label; inserting at rows_.size()
            // keeps the recent-project order and leaves the stretch at the end.
            projectListLayout_->insertWidget(static_cast<int>(rows_.size()), row);
            rows_.append(row);
        }

        if (rows_.isEmpty())
        {
            emptyLabel_->setText(tr("No recent projects.\nCreate a new project or open an "
                                    "existing project folder."));
            emptyLabel_->show();
        } else
        {
            emptyLabel_->hide();
            const bool keepSelection = !previousSelection.isEmpty() &&
                                       std::any_of(rows_.cbegin(), rows_.cend(),
                                                   [&previousSelection](const QWidget *row)
                                                   {
                                                       return static_cast<const ProjectRow *>(row)
                                                                 ->projectPath() ==
                                                              previousSelection;
                                                   });
            selectedPath_ = keepSelection ? previousSelection
                                          : static_cast<ProjectRow *>(rows_.first())->projectPath();
        }
        applyProjectFilter(searchEdit_ != nullptr ? searchEdit_->text() : QString());
        updateRowSelection();
        updateRowIcons();
    }

    void LauncherWindow::applyProjectFilter(const QString &needle)
    {
        const QString trimmed = needle.trimmed();
        int visible = 0;
        for (QWidget *row: rows_)
        {
            const auto *projectRow = static_cast<ProjectRow *>(row);
            const bool matches = trimmed.isEmpty() ||
                                 projectRow->projectName().contains(trimmed, Qt::CaseInsensitive) ||
                                 projectRow->projectPath().contains(trimmed, Qt::CaseInsensitive);
            row->setVisible(matches);
            if (matches) { ++visible; }
        }
        if (emptyLabel_ == nullptr) { return; }
        if (rows_.isEmpty())
        {
            emptyLabel_->setText(tr("No recent projects.\nCreate a new project or open an "
                                    "existing project folder."));
        } else if (visible == 0)
        {
            emptyLabel_->setText(tr("No projects match \u201c%1\u201d.").arg(trimmed));
        }
        emptyLabel_->setVisible(visible == 0);
    }

    void LauncherWindow::updateRowSelection()
    {
        for (QWidget *row: rows_)
        {
            auto *projectRow = static_cast<ProjectRow *>(row);
            projectRow->setSelected(projectRow->projectPath() == selectedPath_);
        }
    }

    void LauncherWindow::updateNavIcons()
    {
        if (navGroup_ == nullptr) { return; }
        const QColor accent = app_.theme().color(ThemeColorRole::Accent);
        const QColor detail = app_.theme().color(ThemeColorRole::TextDim);
        const auto applyIcon = [](QToolButton *button, const char *resource, const QColor &color)
        {
            if (button == nullptr) { return; }
            button->setIcon(tintedSvgIcon(QString::fromLatin1(resource), color, 18));
        };
        applyIcon(projectsNav_, kProjectsIcon,
                  projectsNav_->isChecked() ? accent : detail);
        applyIcon(settingsNav_, kSettingsIcon,
                  settingsNav_->isChecked() ? accent : detail);
        applyIcon(aboutNav_, kAboutIcon, aboutNav_->isChecked() ? accent : detail);
    }

    void LauncherWindow::updateRowIcons()
    {
        const bool lightTheme = app_.theme().theme() == QStringLiteral("light");
        for (QWidget *row: rows_) { static_cast<ProjectRow *>(row)->applyTheme(lightTheme); }
        updateNavIcons();
        updateRowSelection();
    }

    void LauncherWindow::openProject(const QString &path) { app_.openProject(path, this); }

    void LauncherWindow::showProjectMenu(const QString &path, const QPoint &globalPos)
    {
        // The context menu acts on the row it was opened from; keep the row
        // selection in sync so the launcher-wide Delete Project shortcut targets
        // the same project.
        selectedPath_ = path;
        updateRowSelection();

        QMenu menu(this);
        QAction *openAction = menu.addAction(tr("Open Project"));
        QAction *revealAction = menu.addAction(tr("Show in File Manager"));
        QAction *copyAction = menu.addAction(tr("Copy Path"));
        menu.addSeparator();
        QAction *renameAction = menu.addAction(tr("Rename..."));
        menu.addSeparator();
        QAction *removeAction = menu.addAction(tr("Remove from Recent Projects"));
        menu.addSeparator();
        QAction *deleteAction = menu.addAction(tr("Delete Project..."));
        // Shown next to the menu entry; the launcher QShortcut handles the key
        // when no menu is open.
        deleteAction->setShortcut(projectDeleteShortcut());
        // macOS hides action shortcuts in context menus by default; the menu is the
        // primary place where users discover this destructive command, so show it.
        deleteAction->setShortcutVisibleInContextMenu(true);
        QAction *chosen = menu.exec(globalPos);
        if (chosen == nullptr) { return; }
        if (chosen == openAction) { openProject(path); } else if (chosen == revealAction)
        {
            revealProject(path);
        } else if (chosen == copyAction) { copyProjectPath(path); } else if (
            chosen == renameAction)
        {
            renameProject(path);
        } else if (chosen == removeAction) { removeProject(path); } else if (
            chosen == deleteAction)
        {
            deleteProject(path);
        }
    }

    void LauncherWindow::renameProject(const QString &path)
    {
        const ProjectSummary summary = Project::summarize(path, app_.i18n().locale());
        if (!summary.valid)
        {
            QMessageBox::warning(this, tr("Rename project"),
                                 summary.error.isEmpty() ? tr("Unknown error.") : summary.error);
            return;
        }
        bool accepted = false;
        const QString name = QInputDialog::getText(
            this, tr("Rename project"), tr("Project name:"), QLineEdit::Normal, summary.name,
            &accepted);
        if (!accepted) { return; }
        const QString trimmed = name.trimmed();
        if (trimmed.isEmpty() || trimmed == summary.name) { return; }
        QString error;
        if (!Project::renameProjectFolder(path, trimmed, &error))
        {
            QMessageBox::warning(this, tr("Rename failed"),
                                 error.isEmpty() ? tr("Unknown error.") : error);
            return;
        }
        refreshProjects();
    }

    void LauncherWindow::revealProject(const QString &path) { openInFileManager(path); }

    void LauncherWindow::copyProjectPath(const QString &path)
    {
        QApplication::clipboard()->setText(QDir::toNativeSeparators(path));
    }

    void LauncherWindow::removeProject(const QString &path)
    {
        if (path == selectedPath_) { selectedPath_.clear(); }
        app_.settings().removeRecentProject(path);
        app_.settings().save();
        refreshProjects();
    }

    void LauncherWindow::deleteProject(const QString &path)
    {
        const QString target = path.trimmed().isEmpty() ? selectedPath_ : path.trimmed();
        if (target.isEmpty()) { return; }

        // The launcher is only visible while no project session is open, but a
        // destructive command must never delete the folder the editor is using.
        if (app_.project().isOpen())
        {
            const QString openRoot = QFileInfo(app_.project().rootPath()).canonicalFilePath();
            const QString targetRoot = QFileInfo(target).canonicalFilePath();
            if (!openRoot.isEmpty() && openRoot == targetRoot)
            {
                QMessageBox::warning(this, tr("Delete project"),
                                     tr("Close the project before deleting it."));
                return;
            }
        }

        const ProjectSummary summary = Project::summarize(target, app_.i18n().locale());
        const QString displayName = summary.valid ? summary.name : QFileInfo(target).fileName();
        const QString folder =
                summary.valid ? summary.rootPath : QFileInfo(target).absoluteFilePath();

        QMessageBox box(this);
        box.setWindowTitle(tr("Delete project"));
        box.setIcon(QMessageBox::Warning);
        box.setText(tr("Delete the project \"%1\"?").arg(displayName));
        box.setInformativeText(
                tr("This permanently deletes the project folder and everything inside it:\n%1\n\n"
                   "This cannot be undone.").arg(QDir::toNativeSeparators(folder)));
        box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
        box.setDefaultButton(QMessageBox::No);
        // Clearer than Yes/No for an irreversible command; the roles stay the
        // standard ones (No is the safe default and reacts to Escape).
        if (QAbstractButton *deleteButton = box.button(QMessageBox::Yes))
        {
            deleteButton->setText(tr("Delete"));
        }
        if (QAbstractButton *cancelButton = box.button(QMessageBox::No))
        {
            cancelButton->setText(tr("Cancel"));
        }
        if (box.exec() != QMessageBox::Yes) { return; }

        QString error;
        if (!deleteProjectFolder(folder, &error))
        {
            QMessageBox::warning(this, tr("Delete failed"),
                                 error.isEmpty() ? tr("Unknown error.") : error);
            return;
        }

        // Forget the deleted folder: recent list, restore-last-project session and
        // the selection used by the launcher shortcut.
        app_.settings().removeRecentProject(folder);
        app_.settings().removeRecentProject(target);
        const QString lastProject = app_.settings().lastProject();
        if (!lastProject.isEmpty() &&
            (QDir::cleanPath(lastProject) == QDir::cleanPath(folder) ||
             QDir::cleanPath(lastProject) == QDir::cleanPath(target)))
        {
            app_.settings().setLastProject(QString());
            app_.settings().setLastProjectWasOpen(false);
        }
        app_.settings().save();
        if (selectedPath_ == folder || selectedPath_ == target) { selectedPath_.clear(); }
        refreshProjects();
    }

    void LauncherWindow::updateDeleteShortcutState()
    {
        if (deleteShortcut_ == nullptr || pages_ == nullptr) { return; }
        // Cmd+Delete is "delete to the beginning of the line" in a text field on
        // macOS; do not steal it from the project search box. The shortcut only
        // exists on the Projects page anyway.
        QWidget *focus = QApplication::focusWidget();
        const bool textEditing = qobject_cast<QLineEdit *>(focus) != nullptr;
        deleteShortcut_->setEnabled(pages_->currentIndex() == ProjectsPage && !textEditing);
    }

    void LauncherWindow::present()
    {
        if (!placed_) { placeOnScreen(); }
        if (!isVisible()) { show(); }
        raise();
        activateWindow();
    }

    void LauncherWindow::placeOnScreen()
    {
        QScreen *screen = QGuiApplication::primaryScreen();
        if (screen == nullptr) { return; }
        const QRect available = screen->availableGeometry();
        // Keep the left edge where the 768-wide launcher design sits when
        // centered: the 960-wide window then extends to the right and never
        // pushes the sidebar or page chrome sideways. Only a screen too narrow
        // for the full width pulls the window back into view.
        const int anchoredX = available.center().x() - kWindowAnchorWidth / 2;
        const int x = std::clamp(anchoredX, available.left(),
                                 std::max(available.left(), available.right() - width() + 1));
        // The height is unchanged, so the vertical placement stays centered.
        const int y = available.center().y() - rect().center().y();
        move(x, y);
        placed_ = true;
    }

    void LauncherWindow::showEvent(QShowEvent *event)
    {
        QWidget::showEvent(event);
        if (!placed_) { placeOnScreen(); }
        refreshProjects();
        updateNavIcons();
        updateDeleteShortcutState();
    }

    void LauncherWindow::closeEvent(QCloseEvent *event)
    {
        if (!app_.requestQuit(this))
        {
            event->ignore();
            return;
        }
        event->accept();
    }
} // namespace vstg::designer
