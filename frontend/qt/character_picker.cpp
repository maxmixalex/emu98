#include "desktop_shell.hpp"
#include "character_picker.hpp"
#include "localization.hpp"
#include "../../core/basic_tokens.hpp"
#include "emu98/program_source.hpp"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace emu98::desktop {
namespace {
QString hex_code(u16 code) {
    return QString::number(code, 16).toUpper().rightJustified(code > 255 ? 4 : 2, '0');
}
} // namespace
QIcon program_glyph(const std::vector<u8>& columns, const QPalette& palette, int scale) {
    QIcon icon;
    for (auto mode : {QIcon::Normal, QIcon::Selected}) {
        QPixmap image(int(columns.size()) * scale, 8 * scale);
        image.fill(mode == QIcon::Selected ? palette.color(QPalette::Highlight)
                                           : QColor(Qt::transparent));
        QPainter painter(&image);
        const auto color =
            palette.color(mode == QIcon::Normal ? QPalette::Text : QPalette::HighlightedText);
        for (std::size_t x = 0; x < columns.size(); ++x)
            for (int y = 0; y < 8; ++y)
                if (columns[x] & (1u << y))
                    painter.fillRect(int(x) * scale, y * scale, scale, scale, color);
        painter.end();
        icon.addPixmap(image, mode);
    }
    return icon;
}
namespace {
enum Role : u16 { Source = Qt::UserRole, Page, Description, Glyph, Hex };
} // namespace

QString pick_character(QWidget* parent, const ProgramFont& font) {
    QDialog dialog(parent);
    dialog.setWindowTitle(ui("Calculator characters"));
    dialog.setObjectName(QStringLiteral("program-character-picker"));
    size_desktop_window(dialog, {400, 300}, {580, 440});
    auto* layout = new QVBoxLayout(&dialog);
    auto* filters = new QHBoxLayout;
    auto* query = new QLineEdit;
    query->setObjectName(QStringLiteral("character-search"));
    query->setClearButtonEnabled(true);
    query->setPlaceholderText(ui("Search by character or hexadecimal code"));
    filters->addWidget(query, 1);
    auto* page = new QComboBox;
    page->addItem(ui("All pages"), -1);
    filters->addWidget(page);
    layout->addLayout(filters);
    auto* grid = new QListWidget;
    grid->setObjectName(QStringLiteral("character-grid"));
    grid->setViewMode(QListView::IconMode);
    grid->setMovement(QListView::Static);
    grid->setResizeMode(QListView::Adjust);
    grid->setUniformItemSizes(true);
    grid->setTextElideMode(Qt::ElideNone);
    grid->setSelectionMode(QAbstractItemView::SingleSelection);
    grid->setIconSize(QSize(24, 32));
    grid->setGridSize(QSize(std::max(60, grid->fontMetrics().horizontalAdvance("FFFF") + 14),
                            44 + grid->fontMetrics().height()));
    grid->setWordWrap(false);
    layout->addWidget(grid, 1);
    auto* detail = new QLabel;
    detail->setTextFormat(Qt::PlainText);
    detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(detail);
    auto* buttons = new QDialogButtonBox;
    auto* insert = buttons->addButton(ui("Insert"), QDialogButtonBox::AcceptRole);
    insert->setDefault(true);
    buttons->addButton(ui("Cancel"), QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);

    // Keep encoded identity independent from the label: several printable
    // characters have an identical spelling but distinct calculator codes.
    for (const auto high : {0, 0x7f, 0xe5, 0xe6, 0xe7}) {
        const auto before = grid->count();
        for (unsigned low = 0; low < 256; ++low) {
            const auto code = u16((unsigned(high) << 8) | low);
            const auto columns = font.columns(code);
            if (font.available() && columns.empty())
                continue;
            const auto& entries = basic_tokens::entries;
            const auto it = std::ranges::lower_bound(entries, code, {}, &basic_tokens::Entry::code);
            QString label;
            if (code >= 32 && code < 127)
                label = QChar(code);
            else if (it != entries.end() && it->code == code)
                label = QString::fromUtf8(it->text.data(), qsizetype(it->text.size()));
            if (!font.available() && (label.size() != 1 || !label.front().isPrint()))
                continue;
            std::vector<u8> bytes;
            if (high)
                bytes.push_back(u8(high));
            bytes.push_back(u8(low));
            const auto text = basic_source(bytes);
            if (text.empty() || basic_code(text) != bytes)
                continue;
            const auto source = QString::fromStdString(text);
            const auto hex = hex_code(code);
            const auto description = QStringLiteral("0x") + hex + "    " + label +
                                     (label == source ? QString{} : "    " + source);
            auto* item = new QListWidgetItem(grid);
            item->setSizeHint(grid->gridSize() - QSize(2, 2));
            if (!columns.empty()) {
                item->setIcon(program_glyph(columns, grid->palette(), 4));
                item->setText(hex);
            } else
                item->setText(label + "\n" + hex);
            item->setTextAlignment(Qt::AlignCenter);
            item->setToolTip(description.toHtmlEscaped());
            item->setData(Source, source);
            item->setData(Page, high);
            item->setData(Description, description);
            item->setData(Glyph, label);
            item->setData(Hex, hex);
        }
        if (grid->count() > before)
            page->addItem(high ? "0x" + hex_code(u16(high)) + "xx" : "0x00–0xFF", high);
    }
    auto select = [&] {
        auto* item = grid->currentItem();
        insert->setEnabled(item && !item->isHidden());
        detail->setText(insert->isEnabled() ? item->data(Description).toString()
                                            : ui("No matching characters"));
    };
    auto filter = [&] {
        const auto input = query->text();
        const auto word = input == " " ? input : input.trimmed();
        const auto prefix = page->currentData().toInt();
        const bool by_code = word.startsWith("0x", Qt::CaseInsensitive);
        const auto hex = by_code ? word.mid(2) : word;
        int best = 4;
        QListWidgetItem* first = nullptr;
        for (int i = 0; i < grid->count(); ++i) {
            auto* item = grid->item(i);
            const auto label = item->data(Glyph).toString();
            const auto code = item->data(Hex).toString();
            // Both the displayed "0x" and the hidden fallback "\x{...}" contain
            // an x. Match the character and the actual code independently.
            const bool literal = !by_code && label == word;
            const bool exact = !hex.isEmpty() && code.compare(hex, Qt::CaseInsensitive) == 0;
            const bool named = !by_code && label.contains(word, Qt::CaseInsensitive);
            const bool encoded =
                (by_code || hex.size() > 1) && code.contains(hex, Qt::CaseInsensitive);
            const int rank = word.isEmpty() || literal ? 0
                             : exact                   ? 1
                             : named                   ? 2
                             : encoded                 ? 3
                                                       : 4;
            const bool keep = (prefix < 0 || prefix == item->data(Page).toInt()) && rank < 4;
            item->setHidden(!keep);
            if (keep && rank < best) {
                best = rank;
                first = item;
            }
        }
        grid->setCurrentItem(first);
        if (first)
            grid->scrollToItem(first);
        select();
    };
    QObject::connect(query, &QLineEdit::textChanged, &dialog, filter);
    QObject::connect(page, &QComboBox::currentIndexChanged, &dialog, filter);
    QObject::connect(grid, &QListWidget::currentItemChanged, &dialog, select);
    QObject::connect(grid, &QListWidget::itemActivated, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    filter();
    query->setFocus();
    if (dialog.exec() != QDialog::Accepted || !grid->currentItem())
        return {};
    return grid->currentItem()->data(Source).toString();
}
} // namespace emu98::desktop
