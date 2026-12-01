#include "modules/config/KeyCaptureButton.hpp"

#include <QKeyEvent>
#include <QMouseEvent>

#include "framework/i18n/LanguageManager.hpp"
#include "modules/config/ConfigSupport.hpp"

namespace vstg::designer
{
    namespace
    {
        QString localized(const LanguageManager *i18n, const char *key, const char *fallback)
        {
            if (i18n != nullptr) { return i18n->translate(QString::fromUtf8(key), QString::fromUtf8(fallback)); }
            return QString::fromUtf8(fallback);
        }
    } // namespace


    KeyCaptureButton::KeyCaptureButton(const LanguageManager *i18n, QWidget *parent)
        : QPushButton(parent), i18n_(i18n)
    {
        setFocusPolicy(Qt::StrongFocus);
        setMinimumWidth(78);
        setAutoDefault(false);
        setCursor(Qt::PointingHandCursor);
        refreshText();
        setToolTip(localized(i18n_, "config.bindings.captureHint",
                             "Click, then press a key to assign it. Right-click clears the slot; clicking elsewhere cancels."));
    }

    void KeyCaptureButton::setCode(int code)
    {
        code_ = code;
        if (!capturing_) { refreshText(); }
    }

    QString KeyCaptureButton::codeLabel(int code) { return keyCodeName(code); }

    void KeyCaptureButton::refreshText()
    {
        if (code_ == 0) { setText(localized(i18n_, "config.bindings.unbound", "Unbound")); } else
        {
            setText(codeLabel(code_));
        }
        setToolTip(localized(i18n_, "config.bindings.logicalHint",
                             "Platform-independent key code stored in the KeyBinding (%1)")
            .arg(code_));
    }

    void KeyCaptureButton::beginCapture()
    {
        capturing_ = true;
        setText(localized(i18n_, "config.bindings.pressKey", "Press a key…"));
        setFocus(Qt::MouseFocusReason);
    }

    void KeyCaptureButton::endCapture()
    {
        capturing_ = false;
        refreshText();
    }

    void KeyCaptureButton::mousePressEvent(QMouseEvent *event)
    {
        if (event->button() == Qt::LeftButton)
        {
            beginCapture();
            event->accept();
            return;
        }
        if (event->button() == Qt::RightButton)
        {
            // Clear the slot (kept on the right button so every key stays bindable,
            // including Backspace and Delete).
            endCapture();
            if (code_ != 0)
            {
                code_ = 0;
                refreshText();
                emit codeCaptured(0);
            }
            event->accept();
            return;
        }
        QPushButton::mousePressEvent(event);
    }

    void KeyCaptureButton::keyPressEvent(QKeyEvent *event)
    {
        if (!capturing_)
        {
            QPushButton::keyPressEvent(event);
            return;
        }
        if (event->key() == Qt::Key_Escape && code_ == 0)
        {
            // Esc is a valid binding (pause); only use it to cancel an empty slot.
            endCapture();
            event->accept();
            return;
        }
        const int code = keyCodeFromQtKey(event->key());
        if (code == 0)
        {
            event->accept(); // unknown key: keep capturing so the user can retry
            return;
        }
        endCapture();
        code_ = code;
        refreshText();
        emit codeCaptured(code_);
        event->accept();
    }

    void KeyCaptureButton::focusOutEvent(QFocusEvent *event)
    {
        if (capturing_) { endCapture(); }
        QPushButton::focusOutEvent(event);
    }
} // namespace vstg::designer
