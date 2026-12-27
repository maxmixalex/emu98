#include "editor_tools.hpp"
#include "code_editor.hpp"
#include "localization.hpp"
#include <QApplication>
#include <QColorDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
namespace emu98::desktop {
QIcon editor_icon(const QPalette& palette, ToolIcon kind) {
    QPixmap image(40, 40);
    image.fill(Qt::transparent);
    image.setDevicePixelRatio(2);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const auto ink = palette.color(QPalette::WindowText);
    const auto accent = palette.color(QPalette::Highlight);
    p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const auto color = [&] {
        p.setPen(QPen(accent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    switch (kind) {
    case ToolIcon::external:
        p.drawPolyline(QPolygonF{{9, 4}, {3, 4}, {3, 17}, {16, 17}, {16, 11}});
        color();
        p.drawPolyline(QPolygonF{{11, 3}, {17, 3}, {17, 9}});
        p.drawLine(9, 11, 17, 3);
        break;
    case ToolIcon::settings:
        p.translate(10, 10);
        p.drawEllipse(QPointF(), 6, 6);
        for (int i = 0; i < 8; ++i) {
            p.drawLine(0, 6, 0, 8);
            p.rotate(45);
        }
        color();
        p.drawEllipse(QPointF(), 2.2, 2.2);
        break;
    case ToolIcon::program:
        p.drawRoundedRect(QRectF(1.5, 2, 17, 16), 2, 2);
        p.drawLine(2, 6, 18, 6);
        color();
        p.drawPolyline(QPolygonF{{7, 9}, {4, 12}, {7, 15}});
        p.drawPolyline(QPolygonF{{13, 9}, {16, 12}, {13, 15}});
        p.drawLine(11, 9, 9, 15);
        break;
    case ToolIcon::macro:
        p.drawRoundedRect(QRectF(1, 4, 18, 12), 2, 2);
        for (int y : {7, 10})
            for (int x : {4, 7, 10, 13, 16})
                p.drawPoint(x, y);
        color();
        p.drawLine(6, 13, 14, 13);
        break;
    case ToolIcon::create:
        p.drawPolygon(QPolygonF{{4, 2}, {12, 2}, {16, 6}, {16, 18}, {4, 18}});
        p.drawPolyline(QPolygonF{{12, 2}, {12, 6}, {16, 6}});
        color();
        p.drawLine(7, 11, 13, 11);
        p.drawLine(10, 8, 10, 14);
        break;
    case ToolIcon::open:
        p.drawPolyline(QPolygonF{{2, 16}, {2, 4}, {8, 4}, {10, 6}, {16, 6}, {16, 9}});
        color();
        p.drawPolygon(QPolygonF{{2, 16}, {5, 9}, {19, 9}, {16, 16}});
        break;
    case ToolIcon::find:
        p.drawEllipse(QRectF(2, 2, 11, 11));
        p.drawLine(12, 12, 17, 17);
        break;
    case ToolIcon::upload:
        p.drawPolyline(QPolygonF{{2, 12}, {2, 17}, {18, 17}, {18, 12}});
        color();
        p.drawPolyline(QPolygonF{{5, 8}, {10, 3}, {15, 8}});
        p.drawLine(10, 3, 10, 13);
        break;
    case ToolIcon::run:
        p.setBrush(QColor(0x39a85a));
        p.drawPolygon(QPolygonF{{5, 3}, {16, 10}, {5, 17}});
        break;
    case ToolIcon::stop:
        p.setBrush(QColor(0xe36457));
        p.drawRect(QRectF(4, 4, 12, 12));
        break;
    case ToolIcon::over:
        p.drawPoint(10, 15);
        color();
        p.drawArc(QRectF(3, 5, 14, 12), 0, 180 * 16);
        p.drawPolyline(QPolygonF{{13, 9}, {17, 11}, {19, 7}});
        break;
    case ToolIcon::into:
    case ToolIcon::out:
        if (kind == ToolIcon::out) {
            p.translate(0, 20);
            p.scale(1, -1);
        }
        p.drawLine(6, 17, 14, 17);
        color();
        p.drawLine(10, 2, 10, 13);
        p.drawPolyline(QPolygonF{{6, 9}, {10, 13}, {14, 9}});
        break;
    case ToolIcon::save:
    case ToolIcon::save_as:
        p.drawPolygon(QPolygonF{{3, 3}, {14, 3}, {17, 6}, {17, 17}, {3, 17}});
        p.drawRect(QRectF(6, 3, 6, 5));
        p.drawRect(QRectF(6, 12, 8, 5));
        if (kind == ToolIcon::save_as) {
            p.setPen(QPen(palette.color(QPalette::Window), 6));
            p.drawLine(11, 17, 17, 11);
            p.setPen(QPen(accent, 3));
            p.drawLine(11, 17, 17, 11);
        }
        break;
    case ToolIcon::undo:
    case ToolIcon::redo:
        if (kind == ToolIcon::redo) {
            p.translate(20, 0);
            p.scale(-1, 1);
        }
        p.drawPolyline(QPolygonF{{7, 3}, {3, 7}, {7, 11}});
        p.drawLine(3, 7, 12, 7);
        p.drawArc(QRect(7, 7, 10, 10), 90 * 16, -180 * 16);
        p.drawLine(12, 17, 8, 17);
        break;
    case ToolIcon::go_to:
        for (int y : {4, 10, 16})
            p.drawLine(10, y, 17, y);
        p.setPen(QPen(accent, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{3, 7}, {6, 10}, {3, 13}});
        break;
    }
    return QIcon(image);
}

namespace {
constexpr std::array names = {"background", "text",       "keyword",   "number",  "string",
                              "comment",    "operator",   "selection", "current", "execution",
                              "error",      "breakpoint", "gutter"};
EditorColors defaults() {
    const auto pal = QApplication::palette();
    const bool dark = pal.base().color().lightness() < 128;
    return {pal.base().color(),
            pal.text().color(),
            QColor(dark ? 0x95ccff : 0x11519d),
            QColor(dark ? 0xb8dda3 : 0x147653),
            QColor(dark ? 0xffbd8e : 0xa34415),
            QColor(dark ? 0x9fcf96 : 0x327046),
            QColor(dark ? 0xdcb1ff : 0x773b92),
            pal.highlight().color(),
            pal.highlight().color(),
            QColor(0xf6b21d),
            QColor(dark ? 0xff9393 : 0xba2828),
            QColor(0xc83232),
            pal.alternateBase().color()};
}
QString key(int i) {
    return QStringLiteral("editor/colors/") + QString::fromLatin1(names.at(i));
}
EditorColors& active() {
    static EditorColors colors = [] {
        auto values = defaults();
        const QSettings settings;
        for (int i = 0; i < int(Ink::count); ++i) {
            const QColor custom(settings.value(key(i)).toString());
            if (custom.isValid())
                values[i] = custom;
        }
        return values;
    }();
    return colors;
}
} // namespace
QColor ink(Ink role) {
    return active().at(int(role));
}
EditorColors editor_colors() {
    return active();
}
void save_colors(const EditorColors& draft) {
    if (active() == draft)
        return;
    QSettings settings;
    const auto base = defaults();
    for (int i = 0; i < int(Ink::count); ++i) {
        if (draft[i] == base[i])
            settings.remove(key(i));
        else
            settings.setValue(key(i), draft[i].name());
    }
    active() = draft;
    for (auto* w : QApplication::allWidgets())
        if (auto* editor = dynamic_cast<CodeEditor*>(w))
            editor->refresh_colors();
}
void edit_colors(QFormLayout* form, EditorColors& draft) {
    const QStringList labels = {ui("Background"),      ui("Text"),      ui("Keywords"),
                                ui("Numbers"),         ui("Strings"),   ui("Comments"),
                                ui("Operators"),       ui("Selection"), ui("Current line"),
                                ui("Execution line"),  ui("Error"),     ui("Breakpoint"),
                                ui("Line number area")};
    auto* table = new QTableWidget(int(Ink::count), 2);
    table->setObjectName(QStringLiteral("editor-colors"));
    table->horizontalHeader()->hide();
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->setDefaultSectionSize(27);
    table->setMinimumHeight(13 * 27 + 4);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    const auto refresh = [table, &draft] {
        for (int i = 0; i < table->rowCount(); ++i) {
            auto* button = qobject_cast<QPushButton*>(table->cellWidget(i, 1));
            button->setText(draft[i].name().toUpper());
            QPixmap block(56, 16);
            block.fill(draft[i]);
            button->setIcon(QIcon(block));
            button->setIconSize(block.size());
            auto* item = table->item(i, 0);
            item->setForeground(draft[int(Ink::text)]);
            item->setBackground(draft[0]);
            if (i >= int(Ink::keyword) && i <= int(Ink::op))
                item->setForeground(draft[i]);
        }
    };
    for (int i = 0; i < table->rowCount(); ++i) {
        table->setItem(i, 0, new QTableWidgetItem(labels.at(i)));
        auto* button = new QPushButton(table);
        button->setAccessibleName(labels.at(i));
        button->setToolTip(ui("Choose a color for %1").arg(labels.at(i)));
        table->setCellWidget(i, 1, button);
        QObject::connect(button, &QPushButton::clicked, table, [i, table, &draft, refresh] {
            const auto color = QColorDialog::getColor(draft[i], table, table->item(i, 0)->text());
            if (color.isValid()) {
                draft[i] = color;
                refresh();
            }
        });
    }
    refresh();
    form->addRow(table);
    auto* reset = new QPushButton(ui("Restore defaults"));
    QObject::connect(reset, &QPushButton::clicked, table, [&draft, refresh] {
        draft = defaults();
        refresh();
    });
    form->addRow(reset);
}
} // namespace emu98::desktop
