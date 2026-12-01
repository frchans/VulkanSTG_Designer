#pragma once

// =============================================================================
// KeyCaptureButton — QKeySequenceEdit-like capture widget for one KeyBinding
// slot (primary or secondary).
//
// KeyBinding stores a platform independent key code (the same values the project
// generator writes: 87=W, 83=S, 65=A, 68=D, 90=Z, 88=X, 16=Shift, 27=Esc,
// 13=Enter, 8=Backspace, ...). The geometry of the mapping stays inside the
// config module, so creators always see the key they pressed.
//   * click a slot and press a key to assign it,
//   * right-click clears the slot,
//   * clicking elsewhere / focusing out cancels a capture.
// =============================================================================

#include <QPushButton>
#include <QString>

namespace vstg::designer
{
    class LanguageManager;

    class KeyCaptureButton final : public QPushButton
    {
        Q_OBJECT

    public:
        explicit KeyCaptureButton(const LanguageManager *i18n, QWidget *parent = nullptr);

        void setCode(int code);

        [[nodiscard]] int code() const { return code_; }

        // Display name of a platform-independent key code ("W", "Esc", "Shift", ...).
        [[nodiscard]] static QString codeLabel(int code);

        signals:


        void codeCaptured(int code);

    protected:
        void keyPressEvent(QKeyEvent *event) override;

        void mousePressEvent(QMouseEvent *event) override;

        void focusOutEvent(QFocusEvent *event) override;

    private:
        void beginCapture();

        void endCapture();

        void refreshText();

        const LanguageManager *i18n_{nullptr};
        int code_{0};
        bool capturing_{false};
    };
} // namespace vstg::designer
