#include "keybindings.hpp"
#include "localization.hpp"
#include "emu98/keymap.hpp"
#include "emu98/profile.hpp"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <set>

namespace emu98::desktop {
namespace {
QString portable(const QKeySequence& sequence) {
    return sequence.toString(QKeySequence::PortableText);
}
QKeySequence sequence(const QString& text) {
    return QKeySequence::fromString(text, QKeySequence::PortableText);
}
} // namespace
HostBindings default_host_bindings(bool surveying, bool modern) {
    HostBindings result;
    for (const auto& key : key_bindings(modern      ? cg100.id
                                        : surveying ? "fx-fd10-pro"
                                                    : gii_sh4a.id))
        result.emplace(key.name, QStringList{});
    const auto assign = [&result](const std::string& key, Qt::Key host,
                                  Qt::Key alternate = Qt::Key_unknown) {
        auto& values = result.at(key);
        values.append(portable(QKeySequence(host)));
        if (alternate != Qt::Key_unknown)
            values.append(portable(QKeySequence(alternate)));
    };
    assign("EXE", Qt::Key_Return, Qt::Key_Enter);
    assign(modern ? "BACK" : "EXIT", Qt::Key_Escape);
    assign("DEL", Qt::Key_Delete, Qt::Key_Backspace);
    assign(modern ? "HOME" : "MENU", Qt::Key_Home);
    assign(modern ? "AC" : "AC/ON", Qt::Key_End);
    assign("SHIFT", Qt::Key_F7);
    assign("ALPHA", Qt::Key_F8);
    assign(modern ? "TOOLS" : "OPTN", Qt::Key_F9);
    assign("LEFT", Qt::Key_Left);
    assign("RIGHT", Qt::Key_Right);
    assign("UP", Qt::Key_Up);
    assign("DOWN", Qt::Key_Down);
    if (modern) {
        assign("SETTINGS", Qt::Key_F1);
        assign("CATALOG", Qt::Key_F2);
        assign("PREVTAB", Qt::Key_F3);
        assign("NEXTTAB", Qt::Key_F4);
        assign("VARIABLE", Qt::Key_F5);
        assign("FORMAT", Qt::Key_F6);
        assign("PAGEUP", Qt::Key_PageUp);
        assign("PAGEDOWN", Qt::Key_PageDown);
        assign("OK", Qt::Key_Space);
        assign("ON", Qt::Key_F10);
    } else
        for (int i = 0; i < 6; ++i)
            assign("F" + std::to_string(i + 1), Qt::Key(Qt::Key_F1 + i));
    for (const char c : std::string_view("0123456789.+-*/^(),"))
        if (result.contains(std::string(1, c)))
            assign(std::string(1, c), Qt::Key(c));
    if (surveying && !modern) {
        assign("PROG", Qt::Key_P);
        assign("DMS", Qt::Key_D);
        assign("ANS", Qt::Key_A);
        assign("SQUARE", Qt::Key_S);
        assign("SIDE_UP", Qt::Key_PageUp);
        assign("SIDE_DOWN", Qt::Key_PageDown);
        assign("SIDE_EXE", Qt::Key_Insert);
    }
    return result;
}

bool valid_host_bindings(const HostBindings& bindings) {
    const auto defaults =
        default_host_bindings(bindings.contains("SIDE_EXE"), bindings.contains("HOME"));
    if (bindings.size() != defaults.size())
        return false;
    std::set<int> used;
    for (const auto& [key, values] : bindings) {
        if (!defaults.contains(key) || values.size() > 2)
            return false;
        for (const auto& value : values) {
            const auto s = sequence(value);
            if (s.count() != 1 || s[0].key() == Qt::Key_unknown || s[0].key() == Qt::Key_Shift ||
                s[0].key() == Qt::Key_Control || s[0].key() == Qt::Key_Alt ||
                s[0].key() == Qt::Key_Meta ||
                (s[0].keyboardModifiers() &
                 (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | Qt::KeypadModifier)) ||
                !used.insert(s[0].toCombined()).second)
                return false;
        }
    }
    return true;
}

std::string host_key(const HostBindings& bindings, const QKeyEvent& event) {
    const auto modifiers = event.modifiers() & ~Qt::KeypadModifier;
    if (modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
        return {};
    const auto match = [&bindings](QKeyCombination key) -> std::string {
        for (const auto& [guest, values] : bindings)
            for (const auto& value : values)
                if (sequence(value) == QKeySequence(key))
                    return guest;
        return {};
    };
    auto mapped = match(QKeyCombination(modifiers, Qt::Key(event.key())));
    if (!mapped.empty())
        return mapped;
    const auto text = event.text().toLatin1();
    // Layout-dependent symbols (+, *, parentheses, etc.) may require Shift.
    if (modifiers == Qt::ShiftModifier && text.size() == 1 &&
        std::string_view(".+-*/^(),").find(text[0]) != std::string_view::npos)
        return match(QKeyCombination(Qt::NoModifier, Qt::Key(text[0])));
    return {};
}

QWidget* host_bindings_editor(QWidget* parent, const HostBindings& bindings, bool readonly) {
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* table = new QTableWidget(int(bindings.size()), 3, page);
    table->setObjectName(QStringLiteral("bindings-table"));
    table->setHorizontalHeaderLabels({ui("Calculator key"), ui("Primary"), ui("Alternate")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->hide();
    table->setAlternatingRowColors(true);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    int row = 0;
    auto key_font = table->font();
    key_font.setStyleStrategy(QFont::PreferNoShaping); // Keep AC/ON as five literal characters.
    for (const auto& key : key_bindings(bindings.contains("HOME")       ? cg100.id
                                        : bindings.contains("SIDE_EXE") ? "fx-fd10-pro"
                                                                        : gii_sh4a.id)) {
        const auto& values = bindings.at(std::string(key.name));
        auto* label =
            new QTableWidgetItem(QString::fromLatin1(key.name.data(), qsizetype(key.name.size())));
        label->setFont(key_font);
        table->setItem(row, 0, label);
        for (int col = 1; col <= 2; ++col) {
            const auto binding = sequence(values.value(col - 1));
            if (readonly) {
                table->setItem(row, col,
                               new QTableWidgetItem(binding.toString(QKeySequence::NativeText)));
                continue;
            }
            auto* editor = new QKeySequenceEdit(binding, table);
            if (auto* text = editor->findChild<QLineEdit*>())
                text->setPlaceholderText(ui("Press shortcut"));
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
            editor->setMaximumSequenceLength(1);
#endif
            table->setCellWidget(row, col, editor);
        }
        ++row;
    }
    layout->addWidget(table, 1);
    if (readonly)
        return page;
    auto* actions = new QHBoxLayout;
    auto* clear = new QPushButton(ui("Clear selected"), page);
    auto* defaults_button = new QPushButton(ui("Restore defaults"), page);
    actions->addWidget(clear);
    actions->addStretch();
    actions->addWidget(defaults_button);
    layout->addLayout(actions);
    QObject::connect(clear, &QPushButton::clicked, page, [table] {
        if (auto* editor = qobject_cast<QKeySequenceEdit*>(
                table->cellWidget(table->currentRow(), table->currentColumn())))
            editor->clear();
    });
    QObject::connect(
        defaults_button, &QPushButton::clicked, page,
        [table, surveying = bindings.contains("SIDE_EXE"), modern = bindings.contains("HOME")] {
            const auto defaults = default_host_bindings(surveying, modern);
            for (int r = 0; r < table->rowCount(); ++r) {
                const auto values = defaults.at(table->item(r, 0)->text().toStdString());
                for (int col = 1; col <= 2; ++col)
                    qobject_cast<QKeySequenceEdit*>(table->cellWidget(r, col))
                        ->setKeySequence(sequence(values.value(col - 1)));
            }
        });
    return page;
}

HostBindings read_host_bindings_editor(QWidget* editor) {
    auto* table = editor->findChild<QTableWidget*>(QStringLiteral("bindings-table"));
    HostBindings staged;
    for (int r = 0; r < table->rowCount(); ++r) {
        auto& values = staged[table->item(r, 0)->text().toStdString()];
        for (int col = 1; col <= 2; ++col) {
            const auto value =
                portable(qobject_cast<QKeySequenceEdit*>(table->cellWidget(r, col))->keySequence());
            if (!value.isEmpty())
                values.append(value);
        }
    }
    if (!valid_host_bindings(staged))
        throw Fault(ui("Use unique single keys or Shift combinations. Ctrl, Alt and Meta are "
                       "reserved for menus.")
                        .toStdString());
    return staged;
}
} // namespace emu98::desktop
