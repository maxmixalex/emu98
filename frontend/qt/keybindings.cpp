#include "manual.hpp"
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
#include <map>

namespace emu98::desktop {
namespace {
QString portable(const QKeySequence& sequence) {
    return sequence.toString(QKeySequence::PortableText);
}
QKeySequence sequence(const QString& text) {
    return QKeySequence::fromString(text, QKeySequence::PortableText);
}
QString mark_conflicts(QTableWidget* table, bool focus) {
    std::map<QString, QList<QKeySequenceEdit*>> groups;
    for (int r = 0; r < table->rowCount(); ++r)
        for (int c = 1; c <= 2; ++c) {
            auto* edit = qobject_cast<QKeySequenceEdit*>(table->cellWidget(r, c));
            edit->setProperty("binding-row", r);
            edit->setProperty("binding-column", c);
            const auto key = portable(edit->keySequence());
            if (!key.isEmpty())
                groups[key].append(edit);
            if (!edit->toolTip().isEmpty()) {
                edit->setToolTip({});
                edit->setStyleSheet({});
            }
        }
    QString first;
    int top = table->rowCount();
    for (const auto& [key, edits] : groups) {
        if (edits.size() < 2)
            continue;
        QStringList names;
        for (auto* edit : edits)
            names << table->item(edit->property("binding-row").toInt(), 0)->text();
        const auto message =
            ui("Conflicting shortcut %1 (%2)").arg(key, names.join(QStringLiteral(", ")));
        for (auto* edit : edits) {
            edit->setToolTip(message);
            edit->setStyleSheet(QStringLiteral("QLineEdit { border: 2px solid #c44830; }"));
            const int r = edit->property("binding-row").toInt();
            if (r < top) {
                top = r;
                first = message;
                if (focus) {
                    table->setCurrentCell(r, edit->property("binding-column").toInt());
                    table->scrollToItem(table->item(r, 0), QAbstractItemView::PositionAtCenter);
                    edit->setFocus();
                }
            }
        }
    }
    return first;
}
} // namespace
HostBindings default_host_bindings(bool surveying, bool slim) {
    HostBindings result;
    for (const auto& key : key_bindings(surveying ? "fx-fd10-pro"
                                        : slim    ? fx_sh3_slim_boot.id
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
    assign("EXIT", Qt::Key_Escape);
    assign("DEL", Qt::Key_Delete, Qt::Key_Backspace);
    assign("MENU", Qt::Key_Home);
    assign("AC/ON", Qt::Key_End);
    assign("SHIFT", Qt::Key_F7);
    assign("ALPHA", Qt::Key_F8);
    assign("OPTN", Qt::Key_F9);
    assign("LEFT", Qt::Key_Left);
    assign("RIGHT", Qt::Key_Right);
    assign("UP", Qt::Key_Up);
    assign("DOWN", Qt::Key_Down);
    for (int i = 0; i < 6; ++i)
        assign("F" + std::to_string(i + 1), Qt::Key(Qt::Key_F1 + i));
    for (const char c : std::string_view("0123456789.+-*/^(),"))
        if (result.contains(std::string(1, c)))
            assign(std::string(1, c), Qt::Key(c));
    if (slim && !surveying) {
        assign("HELP", Qt::Key_H);
        assign("LIGHT", Qt::Key_L);
    }
    if (surveying) {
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
        default_host_bindings(bindings.contains("SIDE_EXE"), bindings.contains("HELP"));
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
    const auto caps = skin_key_images(parent);
    table->setIconSize(QSize(52, 27));
    table->verticalHeader()->setMinimumSectionSize(32);
    auto key_font = table->font();
    key_font.setStyleStrategy(QFont::PreferNoShaping); // Keep AC/ON as five literal characters.
    for (const auto& key : key_bindings(bindings.contains("SIDE_EXE") ? "fx-fd10-pro"
                                        : bindings.contains("HELP")   ? fx_sh3_slim_boot.id
                                                                      : gii_sh4a.id)) {
        const auto& values = bindings.at(std::string(key.name));
        auto* label =
            new QTableWidgetItem(QString::fromLatin1(key.name.data(), qsizetype(key.name.size())));
        label->setFont(key_font);
        if (auto cap = caps.value(label->text()); !cap.isNull()) {
            const auto scale = table->devicePixelRatioF();
            auto bitmap = QPixmap::fromImage(cap.scaled(
                table->iconSize() * scale, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            bitmap.setDevicePixelRatio(scale);
            label->setIcon(QIcon(bitmap));
            label->setToolTip(label->text());
        }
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
    for (auto* edit : table->findChildren<QKeySequenceEdit*>())
        QObject::connect(edit, &QKeySequenceEdit::keySequenceChanged, table,
                         [table] { (void)mark_conflicts(table, false); });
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
        [table, surveying = bindings.contains("SIDE_EXE"), slim = bindings.contains("HELP")] {
            const auto defaults = default_host_bindings(surveying, slim);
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
    const auto conflict = mark_conflicts(table, true);
    if (!conflict.isEmpty())
        throw Fault(conflict.toStdString());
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
