#pragma once
#include "localization.hpp"
#include <QAction>
#include <QEvent>
#include <QLabel>
#include <QScreen>
#include <QPointer>
#include <QInputDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QLineEdit>
#include <QStyle>
#include <QValidator>
#include <cstdint>
#include <functional>

namespace emu98::desktop {
// Intermediate keeps even an invalid paste editable. Only Acceptable
// enables the default button or submission by Return.
enum class InputKind : std::uint8_t { name, literal };
class NameValidator final : public QValidator {
  public:
    using Check = std::function<QString(const QString&)>;
    explicit NameValidator(QLineEdit* field, Check test, InputKind kind)
        : QValidator(field), test_(std::move(test)), kind_(kind) {}
    QString error(const QString& value) const {
        if (kind_ == InputKind::name && value.trimmed().isEmpty())
            return ui("Enter a name that contains more than just spaces.");
        return test_ ? test_(value) : QString{};
    }
    State validate(QString& value, int&) const override {
        return error(value).isEmpty() ? Acceptable : Intermediate;
    }

  private:
    Check test_;
    InputKind kind_;
};

class InputBalloon final : public QLabel {
  public:
    explicit InputBalloon(QLineEdit* field)
        : QLabel(field, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus |
                            Qt::WindowTransparentForInput),
          field_(field) {
        setObjectName("input-balloon");
        setAttribute(Qt::WA_ShowWithoutActivating);
        setTextFormat(Qt::PlainText);
        setWordWrap(true);
        setMargin(6);
        setForegroundRole(QPalette::ToolTipText);
        setBackgroundRole(QPalette::ToolTipBase);
        setAutoFillBackground(true);
        setFrameShape(QFrame::Box);
        field->installEventFilter(this);
    }
    void refresh() {
        if (text().isEmpty() || !field_->isVisible() || !field_->isEnabled()) {
            hide();
            return;
        }
        if (owner_ != field_->window()) {
            if (owner_)
                owner_->removeEventFilter(this);
            owner_ = field_->window();
            owner_->installEventFilter(this);
        }
        const auto screen = field_->screen()->availableGeometry();
        setMaximumWidth(qMin(420, screen.width()));
        setWordWrap(false);
        if (sizeHint().width() > maximumWidth())
            setWordWrap(true);
        adjustSize();
        const QPoint origin = field_->mapToGlobal(QPoint());
        const int below = origin.y() + field_->height() + 3;
        int x = origin.x(), y = below;
        // A name prompt has its entire button row immediately below the field.
        if (qobject_cast<QInputDialog*>(owner_.data())) {
            const auto frame = owner_->frameGeometry();
            if (frame.right() + 4 + width() <= screen.right()) {
                x = frame.right() + 4;
                y = origin.y();
            } else if (frame.left() - 4 - width() >= screen.left()) {
                x = frame.left() - 4 - width();
                y = origin.y();
            } else {
                y = frame.bottom() + 4;
                if (y + height() > screen.bottom())
                    y = frame.top() - height() - 4;
            }
        } else if (below + height() > screen.bottom()) {
            y = origin.y() - height() - 3;
        }
        move(qBound(screen.left(), x, qMax(screen.left(), screen.right() + 1 - width())),
             qBound(screen.top(), y, qMax(screen.top(), screen.bottom() + 1 - height())));
        show();
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::Hide)
            hide();
        else if (event->type() == QEvent::Move || event->type() == QEvent::Resize ||
                 event->type() == QEvent::Show || event->type() == QEvent::EnabledChange)
            refresh();
        return QLabel::eventFilter(watched, event);
    }

  private:
    QLineEdit* field_;
    QPointer<QWidget> owner_;
};

inline QAction* input_warning(QLineEdit* field) {
    auto* warning = field->addAction(field->style()->standardIcon(QStyle::SP_MessageBoxWarning),
                                     QLineEdit::TrailingPosition);
    warning->setObjectName(QStringLiteral("input-warning"));
    warning->setVisible(false);
    auto* balloon = new InputBalloon(field);
    QObject::connect(warning, &QAction::changed, balloon, [balloon, warning] {
        balloon->setText(warning->isVisible() ? warning->toolTip() : QString{});
        balloon->refresh();
    });
    return warning;
}

inline void show_input_warning(QLineEdit* field, QAction* warning, const QString& message) {
    warning->setVisible(!message.isEmpty());
    warning->setToolTip(message);

    field->setAccessibleDescription(message);
}

class CheckedInputDialog final : public QInputDialog {
  public:
    using QInputDialog::QInputDialog;
    void done(int result) override {
        if (result == QDialog::Accepted && !findChild<QLineEdit*>()->hasAcceptableInput())
            return;
        QInputDialog::done(result);
    }
};
inline QString input_name(QWidget* parent, const QString& title, const QString& label,
                          const QString& initial = {}, bool* accepted = nullptr,
                          NameValidator::Check test = {}, const QString& object_name = {},
                          InputKind kind = InputKind::name) {
    CheckedInputDialog dialog(parent);
    dialog.setObjectName(object_name);
    dialog.setWindowTitle(title);
    dialog.setLabelText(label);
    dialog.setInputMode(QInputDialog::TextInput);
    dialog.setTextValue(initial);
    dialog.setMinimumWidth(320);
    auto* field = dialog.findChild<QLineEdit*>();
    auto* validator = new NameValidator(field, std::move(test), kind);
    field->setValidator(validator);
    // QInputDialog constructs the button box lazily. Materialise it before
    // connecting textChanged so both Return and the button enforce the rule.
    dialog.setOkButtonText(dialog.okButtonText());
    auto* submit = dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
    auto* warning = input_warning(field);
    const auto check = [&](bool modified) {
        const bool valid = field->hasAcceptableInput();
        submit->setEnabled(valid);
        const auto message = valid || (!modified && field->text().isEmpty())
                                 ? QString{}
                                 : validator->error(field->text());
        show_input_warning(field, warning, message);
    };
    QObject::connect(field, &QLineEdit::textChanged, &dialog, [&] { check(true); });
    check(false);
    const bool ok = dialog.exec() == QDialog::Accepted && field->hasAcceptableInput();
    if (accepted)
        *accepted = ok;
    return ok ? field->text() : QString{};
}
} // namespace emu98::desktop
