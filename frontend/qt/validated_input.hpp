#pragma once
#include "localization.hpp"
#include <QAction>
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
            return ui("Invalid name");
        return test_ ? test_(value) : QString{};
    }
    State validate(QString& value, int&) const override {
        return error(value).isEmpty() ? Acceptable : Intermediate;
    }

  private:
    Check test_;
    InputKind kind_;
};

inline QAction* input_warning(QLineEdit* field) {
    auto* warning = field->addAction(field->style()->standardIcon(QStyle::SP_MessageBoxWarning),
                                     QLineEdit::TrailingPosition);
    warning->setObjectName(QStringLiteral("input-warning"));
    warning->setVisible(false);
    return warning;
}

inline void show_input_warning(QLineEdit* field, QAction* warning, const QString& message) {
    warning->setVisible(!message.isEmpty());
    warning->setToolTip(message);
    field->setToolTip(message);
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
    const auto check = [&] {
        const bool valid = field->hasAcceptableInput();
        submit->setEnabled(valid);
        const auto message =
            valid || field->text().isEmpty() ? QString{} : validator->error(field->text());
        show_input_warning(field, warning, message);
    };
    QObject::connect(field, &QLineEdit::textChanged, &dialog, check);
    check();
    const bool ok = dialog.exec() == QDialog::Accepted && field->hasAcceptableInput();
    if (accepted)
        *accepted = ok;
    return ok ? field->text() : QString{};
}
} // namespace emu98::desktop
