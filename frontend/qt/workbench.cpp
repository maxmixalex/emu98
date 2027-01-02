#include <QToolButton>
#include "validated_input.hpp"
#include "background_task.hpp"
#include <QTemporaryDir>
#include "editor_tools.hpp"
#include <QRegularExpression>
#include "guest_task.hpp"
#include "workbench.hpp"
#include "pixel_scaling.hpp"
#include "desktop_shell.hpp"
#include "debug_workspace.hpp"
#include "storage_dialog.hpp"
#include "import_conflicts.hpp"
#include "../cli/msc_mount.hpp"
#include "emu98/msc_mount.hpp"
#include "skin.hpp"
#include "faceplate.hpp"
#include "localization.hpp"
#include "emu98/disassembly.hpp"
#include "emu98/g1a.hpp"
#include "emu98/program_archive.hpp"
#include <QStandardItemModel>
#include "rom_dialogs.hpp"
#include "manual.hpp"
#include "resource_library.hpp"
#include "resource_profiles.hpp"
#include "code_editor.hpp"
#include <QDesktopServices>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDockWidget>
#include <QTimer>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QHelpEvent>
#include <QToolTip>
#include <QInputDialog>
#include <QIcon>
#include <QPixmap>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QMessageBox>
#include <QProgressDialog>
#include <QProgressBar>
#include <QEventLoop>
#include <QStyle>
#include <QPainter>
#include <QPalette>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QKeySequenceEdit>
#include <QAbstractSpinBox>
#include <QTextBlock>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QScreen>
#include <QWindow>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#endif
#include "app_settings.hpp"
#include "preference_controls.hpp"
#include <QStyleFactory>
#include <QLockFile>
#include <QUuid>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QFormLayout>
#include <QGroupBox>
#include <QDateTime>
#include <QStackedWidget>
#include <QStyle>
#include <QStatusBar>
#include <QTextDocument>
#include <QTextBlock>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <set>
#include <array>
#include <limits>
#include <future>
#include <filesystem>
#include <utility>

namespace emu98::desktop {
namespace {
QString hex32(u32 value) {
    return QStringLiteral("%1").arg(qulonglong(value), 8, 16, QLatin1Char('0')).toUpper();
}

QString hex8(u8 value) {
    return QStringLiteral("%1").arg(unsigned(value), 2, 16, QLatin1Char('0')).toUpper();
}

u32 parse_address(QString text) {
    text = text.trimmed();
    if (text.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive))
        text.remove(0, 2);
    bool ok = false;
    const auto value = text.toULongLong(&ok, 16);
    if (!ok || text.isEmpty() || text.startsWith(QLatin1Char('-')) ||
        text.startsWith(QLatin1Char('+')) || value > std::numeric_limits<u32>::max())
        throw Fault(ui("Enter a 32-bit hexadecimal address").toStdString());
    return u32(value);
}

QPlainTextEdit* readout(QWidget* parent, const QString& name) {
    auto* widget = new QPlainTextEdit(parent);
    widget->setObjectName(name);
    widget->setReadOnly(true);
    widget->setLineWrapMode(QPlainTextEdit::NoWrap);
    widget->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    return widget;
}

// Keep a debugger panel's preferred size, but do not let its controls (or a
// long breakpoint/translated label) dictate the minimum size of the entire
// workbench. When a dock is too narrow or short, its contents remain reachable
// through ordinary scrollbars instead of extending past the desktop work area.
void set_scrollable_debug_page(QDockWidget* dock, QWidget* page) {
    auto* viewport = new QScrollArea(dock);
    viewport->setObjectName(dock->objectName() + QStringLiteral("-scroll"));
    viewport->setFrameShape(QFrame::NoFrame);
    viewport->setWidgetResizable(true);
    viewport->setFocusPolicy(Qt::NoFocus);
    viewport->setWidget(page);
    dock->setWidget(viewport);
}

void update_text(QPlainTextEdit* edit, const QString& text) {
    if (edit->toPlainText() != text) {
        auto cursor = edit->textCursor();
        const int position = cursor.position();
        edit->setPlainText(text);
        cursor = edit->textCursor();
        cursor.setPosition(std::min(position, int(text.size())));
        edit->setTextCursor(cursor);
    }
}

enum class DropKind : u8 { invalid, flash, sd, state, storage, resource };

bool sd_drop(const QFileInfo& file, const QString& suffix) {
    if (suffix == QStringLiteral("vhd") || suffix == QStringLiteral("dd"))
        return true;
    if (suffix != QStringLiteral("img") && suffix != QStringLiteral("raw") &&
        suffix != QStringLiteral("bin"))
        return false;
    // The smallest supported SD card is larger than any ROM. Check the
    // container itself only on drop, never on every drag movement.
    const auto supported = [](u64 n) {
        return (n <= SdController::max_image_size &&
                SdController::supported_size(std::size_t(n))) ||
               SparseSdImage::supported_size(n);
    };
    const auto size = file.size();
    return size > 512 && (supported(u64(size)) || supported(u64(size - 512)));
}

DropKind classify_drop(const QMimeData& mime, bool loaded, bool sd_available, QStringList& paths) {
    if (!mime.hasUrls())
        return DropKind::invalid;
    const auto urls = mime.urls();
    if (urls.isEmpty())
        return DropKind::invalid;
    DropKind kind = DropKind::invalid;
    for (const auto& url : urls) {
        if (!url.isLocalFile())
            return DropKind::invalid;
        const QFileInfo file(url.toLocalFile());
        if (!file.isFile())
            return DropKind::invalid;
        const auto suffix = file.suffix().toLower();
        DropKind next = DropKind::invalid;
        if (urls.size() == 1 && sd_available && sd_drop(file, suffix))
            next = DropKind::sd;
        else if (urls.size() == 1 &&
                 (suffix == QStringLiteral("bin") || suffix == QStringLiteral("rom") ||
                  suffix == QStringLiteral("raw") || suffix == QStringLiteral("flash") ||
                  suffix == QStringLiteral("dump") || suffix == QStringLiteral("img") ||
                  suffix == QStringLiteral("e98rom")))
            next = DropKind::flash;
        else if (suffix == QStringLiteral("e98skin") || suffix == QStringLiteral("e98layout") ||
                 suffix == QStringLiteral("lua") || suffix == QStringLiteral("e98lcd") ||
                 suffix == QStringLiteral("e98hotkey") || suffix == QStringLiteral("e98editor"))
            next = DropKind::resource;
        else if (loaded && suffix == QStringLiteral("e98state") && urls.size() == 1)
            next = DropKind::state;
        else if (loaded && (suffix == QStringLiteral("g1a") || suffix == QStringLiteral("g1l") ||
                            suffix == QStringLiteral("g1n") || suffix == QStringLiteral("g1m") ||
                            suffix == QStringLiteral("g1r") || suffix == QStringLiteral("g1e") ||
                            suffix == QStringLiteral("g2m") || suffix == QStringLiteral("g2r") ||
                            suffix == QStringLiteral("g1s") || suffix == QStringLiteral("g1p") ||
                            suffix == QStringLiteral("g3m") || suffix == QStringLiteral("g3r") ||
                            suffix == QStringLiteral("py")))
            next = DropKind::storage;
        if (next == DropKind::invalid || (kind != DropKind::invalid && kind != next))
            return DropKind::invalid;
        kind = next;
        paths.append(file.absoluteFilePath());
    }
    return kind;
}

QString identity_text(std::string_view value) {
    return QString::fromUtf8(value.data(), qsizetype(value.size()));
}

class WaitCursor {
  public:
    WaitCursor() {
        QApplication::setOverrideCursor(Qt::WaitCursor);
    }
    ~WaitCursor() {
        QApplication::restoreOverrideCursor();
    }
};
} // namespace

MemoryInspectorWidgets build_memory_inspector(QDockWidget* dock) {
    auto* mem_page = new QWidget(dock);
    auto* mem_layout = new QVBoxLayout(mem_page);
    auto* row = new QHBoxLayout;
    auto* address = new QLineEdit(QStringLiteral("A0000000"), mem_page);
    address->setObjectName(QStringLiteral("memory-address"));
    auto* count = new QSpinBox(mem_page);
    count->setObjectName(QStringLiteral("memory-count"));
    count->setRange(1, 4096);
    count->setSingleStep(16);
    count->setValue(128);
    auto* read = caption(new QPushButton(mem_page), "Read");
    read->setObjectName(QStringLiteral("memory-read"));
    auto* pc = caption(new QPushButton(mem_page), "PC");
    row->addWidget(caption(new QLabel(mem_page), "Address"));
    row->addWidget(address);
    row->addWidget(count);
    row->addWidget(read);
    row->addWidget(pc);
    mem_layout->addLayout(row);
    auto* watch_row = new QHBoxLayout;
    auto* watch_mode = new QComboBox(mem_page);
    watch_mode->setObjectName(QStringLiteral("watch-mode"));
    watch_mode->addItem(ui("Read"), int(WatchAccess::read));
    watch_mode->addItem(ui("Write"), int(WatchAccess::write));
    watch_mode->addItem(ui("Read / write"), int(WatchAccess::access));
    watch_mode->setCurrentIndex(2);
    auto* watch_add = caption(new QPushButton(mem_page), "Watch range");
    watch_add->setObjectName(QStringLiteral("watch-add"));
    hint(watch_add, "Stop on CPU data access within the entered address and byte count.");
    watch_row->addWidget(watch_mode, 1);
    watch_row->addWidget(watch_add);
    mem_layout->addLayout(watch_row);
    hint(read, "Read-only mapped array memory; no MMIO or TLB translation.");
    hint(address, "Read-only mapped array memory; no MMIO or TLB translation.");
    auto* memory = readout(mem_page, QStringLiteral("memory-view"));
    mem_layout->addWidget(memory);
    set_scrollable_debug_page(dock, mem_page);
    return {address, count, read, pc, watch_mode, watch_add, memory};
}

std::unique_ptr<Machine> open_image(const QString& path) {
    const auto image = load_bytes(path, giii_sh4a_research.flash_bytes);
    return Machine::open_image(image);
}

enum class MenuArt : u8 {
    screenshot,
    film,
    finish_film,
    save_state,
    load_state,
    import_files,
    flash,
    battery,
    display,
    device
};
static QIcon menu_art(const QPalette& palette, MenuArt art) {
    QIcon result;
    for (int size : {16, 20, 24, 32, 48, 64}) {
        QPixmap image(size, size);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.scale(size / 20., size / 20.);
        p.setRenderHint(QPainter::Antialiasing);
        const auto ink = palette.color(QPalette::WindowText);
        const QColor accent = ink.lightness() < 128 ? QColor("#1675b9") : QColor("#71bffa");
        p.setPen(QPen(ink, 1.55, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        switch (art) {
        case MenuArt::display:
            p.drawRoundedRect(QRectF(1.5, 3, 17, 11.5), 1.5, 1.5);
            p.drawLine(QPointF(10, 14.5), QPointF(10, 17.5));
            p.drawLine(QPointF(6, 17.5), QPointF(14, 17.5));
            p.fillRect(QRectF(4, 5.5, 12, 6.5), accent);
            break;
        case MenuArt::battery:
            p.drawRoundedRect(QRectF(1.5, 5, 14.5, 10), 1.7, 1.7);
            p.drawLine(QPointF(18.5, 8.5), QPointF(18.5, 11.5));
            p.fillRect(QRectF(4, 7.5, 7.5, 5), accent);
            break;
        case MenuArt::screenshot:
            p.drawPolygon(QPolygonF{{1.5, 6},
                                    {6, 6},
                                    {7.5, 3.5},
                                    {12.5, 3.5},
                                    {14, 6},
                                    {18.5, 6},
                                    {18.5, 17},
                                    {1.5, 17}});
            p.setPen(QPen(accent, 1.7));
            p.drawEllipse(QPointF(10, 11), 3.5, 3.5);
            p.drawPoint(16, 8);
            break;
        case MenuArt::film:
        case MenuArt::finish_film:
            p.drawRoundedRect(QRectF(1.5, 3, 17, 14), 1, 1);
            for (int x : {4, 16})
                for (int y : {6, 10, 14})
                    p.drawPoint(x, y);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#df3830"));
            if (art == MenuArt::film)
                p.drawEllipse(QPointF(10, 10), 3.5, 3.5);
            else
                p.drawRect(QRectF(7, 7, 6, 6));
            break;
        case MenuArt::save_state:
        case MenuArt::load_state:
            p.drawArc(QRectF(2, 2, 15, 15), 0, 270 * 16);
            p.drawPolyline(QPolygonF{{9.5, 5.5}, {9.5, 9.5}, {6.5, 11.5}});
            p.translate(15, 14);
            if (art == MenuArt::load_state)
                p.rotate(180);
            p.setPen(QPen(accent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(0, -4, 0, 4);
            p.drawPolyline(QPolygonF{{-3, 1}, {0, 4}, {3, 1}});
            break;
        case MenuArt::import_files:
            p.drawPolyline(QPolygonF{{2, 11}, {2, 17}, {18, 17}, {18, 11}});
            p.setPen(QPen(accent, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(10, 2, 10, 13);
            p.drawPolyline(QPolygonF{{6, 9}, {10, 13}, {14, 9}});
            break;
        case MenuArt::device:
        case MenuArt::flash:
            p.drawRoundedRect(QRectF(4, 4, 12, 12), 1.4, 1.4);
            for (int i = 0; i < 4; ++i) {
                for (int x : {7, 10, 13})
                    p.drawLine(x, 2, x, 4);
                p.translate(20, 0);
                p.rotate(90);
            }
            p.setPen(QPen(accent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            if (art == MenuArt::flash)
                p.drawPolyline(QPolygonF{{11, 6.5}, {8, 10}, {12, 10}, {9, 13.5}});
            else {
                p.drawPoint(10, 7);
                p.drawLine(10, 10, 10, 13);
            }
            break;
        }
        p.end();
        result.addPixmap(image);
    }
    return result;
}
class Screen final : public QWidget {
  public:
    explicit Screen(const SkinDefinition& skin, QWidget* parent, bool in_faceplate)
        : QWidget(parent), image_(128, 64, QImage::Format_RGB32), lcd_on_(skin.lcd_on),
          lcd_off_(skin.lcd_off), lcd_frame_(skin.lcd_frame), physical_(skin.physical) {
        if (in_faceplate && skin.display_active_bounds.isValid()) {
            const auto& glass = skin.display_bounds;
            const auto& active = skin.display_active_bounds;
            active_area_ = QRectF(qreal(active.x() - glass.x()) / glass.width(),
                                  qreal(active.y() - glass.y()) / glass.height(),
                                  qreal(active.width()) / glass.width(),
                                  qreal(active.height()) / glass.height());
        }
        setObjectName(in_faceplate ? QStringLiteral("faceplate-lcd")
                                   : QStringLiteral("detached-lcd"));
        // A calibrated screen is positioned by the faceplate. Its logical
        // width may be below 128 while still providing every physical pixel.
        if (!active_area_.isValid())
            setMinimumSize(physical_ ? QSize(128, 64) : QSize(256, 128));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_OpaquePaintEvent);
        image_.fill(lcd_off_);
        setAccessibleName(ui("Calculator LCD"));
    }

    void present(const RuntimeObservation& state) {
        const bool pause = state.loaded && !state.running;
        const bool off = state.loaded && (!state.lcd_enabled || state.deep_standby);
        if (pause != paused_ || off != off_) {
            off_ = off;
            paused_ = pause;
            update();
        }
        present(state.lcd, state.lcd_contrast_offset);
    }
    void present(std::span<const u8, 1024> frame, int contrast) {
        if (contrast_ == contrast && std::equal(frame.begin(), frame.end(), previous_.begin()))
            return;
        contrast_ = contrast;
        std::copy(frame.begin(), frame.end(), previous_.begin());
        redraw();
    }

    void set_palette(const LcdPalette& palette) {
        lcd_on_ = palette.foreground.rgb();
        lcd_off_ = (palette.backlit ? palette.backlight : palette.background).rgb();
        redraw();
    }

    void set_rotation(int degrees) {
        rotation_ = degrees;
        const QSize normal = physical_ ? QSize(128, 64) : QSize(256, 128);
        if (!active_area_.isValid())
            setMinimumSize(rotation_ % 180 ? normal.transposed() : normal);
        update();
    }

    const QImage& image() const {
        return image_;
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const QSize logical = rotation_ % 180 ? size().transposed() : size();
        const bool calibrated = active_area_.isValid();
        // Inactive glass follows the liquid-crystal background (including backlight).
        // Legacy packages without an active rectangle retain their original fit.
        const bool glass_margin = physical_ && logical.height() > (logical.width() + 1) / 2 + 1;
        painter.fillRect(rect(), QColor(calibrated || glass_margin ? lcd_off_ : lcd_frame_));
        QRectF target;
        if (calibrated) {
            const QRectF area((active_area_.x() - 0.5) * logical.width(),
                              (active_area_.y() - 0.5) * logical.height(),
                              active_area_.width() * logical.width(),
                              active_area_.height() * logical.height());
            // Fit after rounding child geometry, keeping the native 2:1 aspect ratio.
            const auto raster = QSizeF(128, 64).scaled(area.size(), Qt::KeepAspectRatio);
            target =
                QRectF(area.center() - QPointF(raster.width() / 2, raster.height() / 2), raster);
        } else {
            const int scale = std::max(1, std::min(logical.width() / 128, logical.height() / 64));
            const QSize target_size = physical_
                                          ? QSize(128, 64).scaled(logical, Qt::KeepAspectRatio)
                                          : QSize(128 * scale, 64 * scale);
            target = QRectF(-target_size.width() / 2.0, -target_size.height() / 2.0,
                            target_size.width(), target_size.height());
        }
        painter.translate(width() / 2.0, height() / 2.0);
        painter.rotate(rotation_);
        pixels::draw(painter, target, image_, &pixel_cache_);
        // This is a host indicator. Leave the guest framebuffer, exports and recording alone.
        if (paused_ || off_) {
            painter.resetTransform();
            painter.fillRect(rect(), overlay_shade);
            auto font = QApplication::font();
            const auto message = off_ ? ui("Screen off") : ui("Paused");
            int px = std::clamp(qRound(target.height() / 10), 11, 18);
            do {
                font.setPixelSize(px--);
            } while (px > 7 && QFontMetrics(font).horizontalAdvance(message) + 34 > width());
            painter.setFont(font);
            const int h = painter.fontMetrics().height();
            const int bar = std::max(2, h / 6);
            const int w = painter.fontMetrics().horizontalAdvance(message) + 3 * bar + 7;
            const int x = (width() - w) / 2;
            const int y = (height() - h) / 2;
            painter.setPen(Qt::white);
            if (off_) {
                painter.drawText(rect(), Qt::AlignCenter, message);
                return;
            }
            for (int delta : {0, 2 * bar})
                painter.fillRect(x + delta, y + h / 6, bar, h - 2 * (h / 6), Qt::white);
            painter.drawText(QRect(x + 3 * bar + 7, y, w - 3 * bar - 7, h), Qt::AlignCenter,
                             message);
        }
    }

  private:
    QImage image_;
    pixels::Cache pixel_cache_;
    std::array<u8, 1024> previous_{};
    QRgb lcd_on_, lcd_off_, lcd_frame_;
    bool physical_ = false, paused_ = false, off_ = false;
    QRectF active_area_; // Normalized to the visible glass; joined faceplate only.
    int rotation_ = 0;

    int contrast_ = 0;
    void redraw() {
        // Approximate the panel response in palette space. At the factory
        // setting preserve the user's palette byte for byte.
        const auto mix = [](QRgb a, QRgb b, int amount) {
            const auto channel = [t = std::clamp(amount, 0, 16)](int x, int y) {
                return (x * (16 - t) + y * t + 8) / 16;
            };
            return qRgb(channel(qRed(a), qRed(b)), channel(qGreen(a), qGreen(b)),
                        channel(qBlue(a), qBlue(b)));
        };
        const auto ink = mix(lcd_on_, lcd_off_, -contrast_);
        const auto paper = mix(lcd_off_, lcd_on_, contrast_);

        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 128; ++x) {
                const bool pixel =
                    (previous_[std::size_t(y * 16 + x / 8)] & (128u >> (x % 8))) != 0;
                image_.setPixel(x, y, pixel ? ink : paper);
            }
        update();
    }
};

// Hold a snapshot while comparing filters. Sampling this preview never
// changes the global renderer or the guest framebuffer.
class ScalingPreview final : public QWidget {
  public:
    ScalingPreview(const QImage& image, double factor, QWidget* parent)
        : QWidget(parent), source_(image) {
        setFixedSize(image.size() * factor);
    }
    void set_image(const QImage& image) {
        source_ = image;
        update();
    }
    void select(int index) {
        mode_ = pixels::Filter(index);
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        pixels::draw(p, rect(), source_, &cache_, mode_);
    }

  private:
    QImage source_;
    pixels::Filter mode_ = pixels::filter();
    pixels::Cache cache_;
};

QImage sample_glyphs(const ProgramFont& font, QRgb ink) {
    // A small numeric test pattern keeps the preview usable before loading a ROM.
    static constexpr u8 digits[10][6] = {{62, 81, 73, 69, 62, 0},  {0, 66, 127, 64, 0, 0},
                                         {66, 97, 81, 73, 70, 0},  {33, 65, 69, 75, 49, 0},
                                         {24, 20, 18, 127, 16, 0}, {39, 69, 69, 69, 57, 0},
                                         {60, 74, 73, 73, 48, 0},  {1, 113, 9, 5, 3, 0},
                                         {54, 73, 73, 73, 54, 0},  {6, 73, 73, 41, 30, 0}};
    const QByteArray text = font.available() ? "sin(X)+3/2" : "0123456789";
    QImage image(6 * int(text.size()), 8, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    int left = 0;
    for (char ch : text) {
        auto columns = font.columns(u8(ch));
        if (columns.empty() && ch >= '0' && ch <= '9') {
            const auto& digit = digits[ch - '0'];
            columns.assign(std::begin(digit), std::end(digit));
        }
        for (int x = 0; x < qMin(6, int(columns.size())); ++x)
            for (int y = 0; y < 8; ++y)
                if (columns[std::size_t(x)] & (1 << y))
                    image.setPixel(left + x, y, ink);
        left += 6;
    }
    return image;
}

QImage sample_screen(QImage image, const LcdPalette& palette) {
    // A blank panel or an isolated cursor gives little visual feedback.
    const auto paper = image.pixel(0, 0);
    int count = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            count += image.pixel(x, y) != paper;
    if (count >= 32 && count <= image.width() * image.height() - 32)
        return image;
    image.fill(palette.backlit ? palette.backlight : palette.background);
    QPainter p(&image);
    p.setPen(palette.foreground);
    p.drawLine(0, 32, 127, 32);
    p.drawLine(63, 0, 63, 63);
    for (int x = 0; x < 128; ++x) {
        if (x % 8 == 7)
            p.drawLine(x, 30, x, 34);
        const auto y = [](int col) { return 32 + qRound(23 * std::sin((col - 63) * 0.082)); };
        p.drawLine(x - 1, y(x - 1), x, y(x));
    }
    for (int y = 0; y < 64; y += 8)
        p.drawLine(61, y, 65, y);
    p.end();
    return image;
}

QWidget* preview_lcd(const SkinDefinition& skin, const std::array<u8, 1024>& frame,
                     const LcdPalette& palette, int contrast, QWidget* parent) {
    auto* screen = new Screen(skin, parent, true);
    screen->set_palette(palette);
    screen->present(frame, contrast);
    return screen;
}

CalculatorWindow::CalculatorWindow(std::unique_ptr<Machine> machine, const QString& source,
                                   bool test_mode)
    : CalculatorWindow(machine ? Session(std::move(machine)) : Session{}, source, test_mode) {}

CalculatorWindow::CalculatorWindow(Session session, const QString& source, bool test_mode)
    : runtime_(std::move(session)), source_(source), test_mode_(test_mode) {
    setAcceptDrops(true);
    qApp->installEventFilter(this);
    setObjectName(QStringLiteral("emu98-workbench"));
    setDockNestingEnabled(true);
    // Programmatic layout changes must not race an in-flight dock animation.
    setAnimated(false);
    build_calculator();
    build_actions();
    build_docks();
    debug_workspace_ = std::make_unique<DebugWorkspace>(*this);
    update_identity();
    if (!test_mode_ && QFileInfo(source_).isFile())
        remember_path(source_);
    refresh_recent_list();
    if (!test_mode_ && !QFileInfo(source_).isFile())
        publish_recent_roms(AppSettings().value(QStringLiteral("recentBackups")).toStringList());
#ifdef Q_OS_WIN
    fullscreen_guard_.setInterval(200);
    connect(&fullscreen_guard_, &QTimer::timeout, this, [this] { refresh_fullscreen_taskbar(); });
#endif
    autosave_timer_.setObjectName("snapshot-autosave");
    connect(&autosave_timer_, &QTimer::timeout, this, &CalculatorWindow::autosave);
    gif_timer_.setTimerType(Qt::PreciseTimer);
    connect(&gif_timer_, &QTimer::timeout, this, [this] { sample_gif(); });
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, [this] { tick(); });
    focus_connection_ =
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget* old, QWidget* now) {
            if (old && old != now && isAncestorOf(old) && !manual_held_.empty() && !script_locked())
                release_manual_inputs();
        });
    resize(420, 760);
    if (!test_mode_)
        restore_preferences();
    if (automatic_skin_ && observation().loaded)
        apply_rom_skin();
    set_running(false);
    timer_.start(16);
    update_actions();
    if (observation().loaded)
        note(ui("ROM opened."));
    else
        refresh();
}

CalculatorWindow::~CalculatorWindow() {
    stop_script();
    set_taskbar_busy(*this, false);
    gif_timer_.stop();
    timer_.stop();
    debug_workspace_.reset();
    detach_serial(false);
    qApp->removeEventFilter(this);
    QObject::disconnect(focus_connection_);
}

void CalculatorWindow::build_calculator() {
    pages_ = new QStackedWidget(this);
    setCentralWidget(pages_);
    auto* welcome = new QWidget(pages_);
    auto* welcome_layout = new QVBoxLayout(welcome);
    welcome_layout->setContentsMargins(28, 28, 28, 28);
    welcome_layout->setSpacing(12);
    auto* title = caption(new QLabel(welcome), "Welcome");
    auto font = title->font();
    font.setPointSize(18);
    font.setBold(true);
    title->setFont(font);
    auto* start = caption(new QLabel(welcome), "Start");
    auto heading = start->font();
    heading.setBold(true);
    start->setFont(heading);
    const auto link = [&](const char* text, QStyle::StandardPixmap icon) {
        auto* button = caption(new QPushButton(welcome), text);
        button->setIcon(style()->standardIcon(icon));
        button->setFlat(true);
        button->setStyleSheet(QStringLiteral("text-align: left; padding: 7px;"));
        welcome_layout->addWidget(button);
        return button;
    };
    welcome_layout->addWidget(title);
    welcome_layout->addSpacing(12);
    welcome_layout->addWidget(start);
    auto* open = link("Open ROM…", QStyle::SP_DialogOpenButton);
    open->setObjectName(QStringLiteral("welcome-open"));
    connect(open, &QPushButton::clicked, this, [this] { choose_open(); });
    auto* wizard = link("ROM wizard…", QStyle::SP_FileDialogContentsView);
    connect(wizard, &QPushButton::clicked, this, [this] { rom_wizard(); });
    auto* recent = caption(new QLabel(welcome), "Recent ROMs");
    recent->setFont(heading);
    welcome_layout->addSpacing(10);
    welcome_layout->addWidget(recent);
    recent_list_ = new QListWidget(welcome);
    recent_list_->setObjectName(QStringLiteral("welcome-recent"));
    recent_list_->setFrameShape(QFrame::NoFrame);
    recent_list_->setAlternatingRowColors(true);
    recent_list_->setMinimumHeight(120);
    recent_list_->setMaximumHeight(240);
    connect(recent_list_, &QListWidget::itemActivated, this,
            [this](QListWidgetItem* item) { load_path(item->data(Qt::UserRole).toString()); });
    welcome_layout->addWidget(recent_list_);
    welcome_empty_ = caption(new QLabel(welcome), "No recent backups");
    welcome_layout->addWidget(welcome_empty_);
    welcome_layout->addStretch();
    pages_->addWidget(welcome);

    calculator_split_ = new QSplitter(Qt::Vertical, pages_);
    calculator_split_->setChildrenCollapsible(false);
    calculator_scroll_ = new QScrollArea(calculator_split_);
    calculator_scroll_->setObjectName(QStringLiteral("calculator-scroll"));
    calculator_scroll_->setWidgetResizable(true);
    calculator_scroll_->setFrameShape(QFrame::NoFrame);
    calculator_scroll_->setFocusPolicy(Qt::NoFocus);
    calculator_split_->addWidget(calculator_scroll_);
    pages_->addWidget(calculator_split_);
    install_skin(QString::fromLatin1(default_skin_path));
    pages_->setCurrentIndex(observation().loaded ? 1 : 0);
}

void CalculatorWindow::select_skin(const QString& path) {
    select_manual_skin(path);
}

void CalculatorWindow::install_skin(const QString& path) {
    if (import_future_ || storage_dialog_active_)
        throw Fault(ui("Storage operation in progress").toStdString());
    const auto skin = load_skin(path);
    const auto observed = observation();
    const auto profile = observed.profile.id;
    // Bundled appearances use the shared logical key names. The machine,
    // not the faceplate, maps them to its physical matrix (including Slim).
    if (!skin.shared_keymap &&
        skin.profile != QString::fromLatin1(profile.data(), qsizetype(profile.size())))
        throw Fault(ui("Skin does not match the machine profile").toStdString());
    // Resolve and validate before disturbing the existing keypad or inputs.
    release_inputs();
    auto* replacement = new QWidget(calculator_scroll_);
    replacement->setFocusPolicy(Qt::StrongFocus);
    auto* outer = new QHBoxLayout(replacement);
    outer->setContentsMargins(10, 10, 10, 10);
    const auto bind_button = [this](QPushButton* button, const std::string& key) {
        connect(button, &QPushButton::pressed, this, [this, key] {
            calculator_->setFocus(Qt::OtherFocusReason);
            press(key);
        });
        connect(button, &QPushButton::released, this, [this, key] { release(key); });
    };
    Screen* screen = nullptr;
    if (skin.physical) {
        outer->setContentsMargins(0, 0, 0, 0);
        auto* body = new Faceplate(skin, replacement);
        body->set_exam_led(observed.exam_led_level);
        screen = new Screen(skin, body, true);
        body->attach_lcd(screen);
        for (const auto& group : skin.groups) {
            for (const auto& entry : group.keys) {
                auto* button = body->findChild<QPushButton*>(QStringLiteral("key-") + entry.key);
                bind_button(button, entry.key.toStdString());
            }
        }
        outer->addWidget(body);
    } else {
        auto* body = new QFrame(replacement);
        body->setObjectName(QStringLiteral("calculator-body"));
        body->setMinimumWidth(352);
        body->setMaximumWidth(520);
        body->setStyleSheet(skin.stylesheet);
        auto* layout = new QVBoxLayout(body);
        layout->setContentsMargins(14, 14, 14, 15);
        layout->setSpacing(7);
        screen = new Screen(skin, body, true);
        layout->addWidget(screen, 1);
        for (const auto& group : skin.groups) {
            auto* grid = new QGridLayout;
            grid->setContentsMargins(0, 0, 0, 0);
            grid->setHorizontalSpacing(5);
            grid->setVerticalSpacing(5);
            for (int column = 0; column < group.columns; ++column)
                grid->setColumnStretch(column, 1);
            layout->addLayout(grid);
            for (const auto& entry : group.keys) {
                auto label = entry.label;
                label.replace(QStringLiteral("&"), QStringLiteral("&&"));
                auto* button = new QPushButton(label, body);
                button->setObjectName(QStringLiteral("key-") + entry.key);
                button->setProperty("keyRole", entry.role);
                button->setAccessibleName(entry.key);
                button->setToolTip(entry.legend.isEmpty() ? entry.key
                                                          : entry.legend.toHtmlEscaped());
                button->setFocusPolicy(Qt::NoFocus);
                button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
                grid->addWidget(button, entry.row, entry.column);
                bind_button(button, entry.key.toStdString());
            }
        }
        outer->addStretch(1);
        outer->addWidget(body, 8);
        outer->addStretch(1);
    }
    display_.skin_foreground = QColor(skin.lcd_on);
    display_.skin_background = QColor(skin.lcd_off);
    screen->present(observed);
    calculator_ = replacement;
    screen_ = screen;
    calculator_scroll_->setWidget(replacement);
    skin_path_ = path;
    if (keyboard_layout_ != skin.keyboard_layout) {
        keyboard_layout_ = skin.keyboard_layout;
        select_hotkeys({}, false);
    }
    if (lcd_dock_) {
        auto* previous = dock_screen_;
        dock_screen_ = new Screen(skin, lcd_dock_, false);
        dock_screen_->setMinimumSize(256, 128);
        lcd_dock_->setWidget(dock_screen_);
        if (previous)
            previous->deleteLater();
        dock_screen_->present(observed);
        set_split_display(split_display_);
    }
    apply_lcd_palette();
    apply_rotations();
    update_manual_skin(this);
    calculator_->setFocus(Qt::OtherFocusReason);
}

void CalculatorWindow::set_split_display(bool enabled, bool preserve_placement) {
    if (!lcd_dock_ || !keypad_dock_ || !dock_screen_ || storage_dialog_active_ || import_future_ ||
        changing_split_)
        return;
    const QScopedValueRollback guard(changing_split_, true);
    release_inputs();
    const bool fresh = enabled && !split_display_ && !preserve_placement;
    const bool joining = !enabled && split_display_ && !preserve_placement;
    if (joining && joined_calculator_width_ == 0)
        joined_calculator_width_ = calculator_scroll_->width();
    if (preserve_placement && enabled != split_display_) {
        joined_dock_widths_.clear();
        joined_calculator_width_ = 0;
    }
    if (fresh) {
        joined_dock_widths_.clear();
        joined_calculator_width_ = pages_->width();
        // Several tabbed/vertically stacked docks share one horizontal
        // column. Remember a single visible representative for each column.
        std::set<std::pair<int, int>> columns;
        for (auto* dock : findChildren<QDockWidget*>(QString{}, Qt::FindDirectChildrenOnly)) {
            const auto area = dockWidgetArea(dock);
            if (dock->isVisible() && !dock->isFloating() && rect().intersects(dock->geometry()) &&
                (area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea) &&
                columns.emplace(dock->geometry().left(), dock->geometry().right()).second)
                joined_dock_widths_[dock->objectName()] = dock->width();
        }
        // Starting a new split must not inherit a debugger tab group or a
        // hidden dock's stale placement. Explicit saved split layouts can
        // still restore independent user positioning.
        for (auto* dock : {lcd_dock_, keypad_dock_}) {
            dock->hide();
            if (dock->isFloating())
                dock->setFloating(false);
            removeDockWidget(dock);
        }
        // Insert a new column next to the entire left area. Splitting a
        // tabbed debugger dock instead would add another tab to its stack.
        addDockWidget(Qt::LeftDockWidgetArea, lcd_dock_, Qt::Horizontal);
        splitDockWidget(lcd_dock_, keypad_dock_, Qt::Vertical);
        split_layout_needs_sizing_ = true;
    }
    split_display_ = enabled;
    if (enabled) {
        if (keypad_dock_->widget() != calculator_scroll_)
            keypad_dock_->setWidget(calculator_scroll_);
        calculator_scroll_->show();
    } else if (keypad_dock_->widget() == calculator_scroll_) {
        keypad_dock_->setWidget(nullptr);
        calculator_split_->addWidget(calculator_scroll_);
        calculator_scroll_->show();
    }
    if (auto* face = calculator_->findChild<QWidget*>(QStringLiteral("calculator-body"))) {
        if (auto* physical = dynamic_cast<Faceplate*>(face))
            physical->set_keypad_only(enabled);
    }
    screen_->setVisible(!enabled);
    sync_calculator_docks();
    if (fresh) {
        QList<QDockWidget*> columns;
        QList<int> widths;
        for (const auto& [name, w] : joined_dock_widths_) {
            auto* dock = findChild<QDockWidget*>(name);
            if (dock && !dock->isFloating()) {
                columns.append(dock);
                widths.append(w);
            }
        }
        columns.append(lcd_dock_);
        widths.append(std::max(280, joined_calculator_width_));
        resizeDocks(columns, widths, Qt::Horizontal);
    }
    apply_rotations();
    if (joining) {
        // Remove the now-empty calculator column rather than leave a hidden
        // nested split influencing the remaining dock area's size hints.
        removeDockWidget(lcd_dock_);
        removeDockWidget(keypad_dock_);
        restore_joined_dock_widths();
    }
    if (isFullScreen())
        queue_fullscreen_sync();
    if (split_action_) {
        const QSignalBlocker block(split_action_);
        split_action_->setChecked(enabled);
    }
    dock_screen_->present(observation());
}

void CalculatorWindow::restore_joined_dock_widths() {
    // A hidden nested calculator column can leave the surrounding dock area
    // with its former combined width. Resize the remaining docks rather than
    // reapplying the entire preset (which would discard user rearrangements).
    if (layout())
        layout()->activate();
    QList<QDockWidget*> docks;
    QList<int> widths;
    for (const auto& [name, width] : joined_dock_widths_) {
        auto* dock = findChild<QDockWidget*>(name);
        if (!dock || dock->isHidden() || dock->isFloating())
            continue;
        const auto area = dockWidgetArea(dock);
        const auto tabs = tabifiedDockWidgets(dock);
        if ((area == Qt::LeftDockWidgetArea || area == Qt::RightDockWidgetArea) &&
            std::none_of(docks.cbegin(), docks.cend(),
                         [&](auto* other) { return tabs.contains(other); })) {
            docks.append(dock);
            widths.append(width);
        }
    }
    if (!docks.empty())
        resizeDocks(docks, widths, Qt::Horizontal);
    if (layout())
        layout()->activate();
    // A remembered joined layout is authoritative: never shrink both sides
    // by the full center shortage (that used to crush the debugger column).
    // For a restored split without a snapshot, distribute the shortage once.
    const int target = std::min(width(), std::max(320, joined_calculator_width_));
    if (docks.empty() && pages_->width() < target) {
        const int shortage = target - pages_->width();
        for (const auto area : {Qt::LeftDockWidgetArea, Qt::RightDockWidgetArea}) {
            QDockWidget* anchor = nullptr;
            for (auto* dock : findChildren<QDockWidget*>(QString{}, Qt::FindDirectChildrenOnly))
                if (dock->isVisible() && !dock->isFloating() && dockWidgetArea(dock) == area &&
                    rect().intersects(dock->geometry()) &&
                    (!anchor || dock->width() > anchor->width()))
                    anchor = dock;
            if (anchor) {
                docks.append(anchor);
                widths.append(anchor->width());
            }
        }
        int remaining = shortage;
        for (qsizetype i = 0; i < docks.size(); ++i) {
            const int share = remaining / int(docks.size() - i);
            const int reduction =
                std::min(share, std::max(0, widths[i] - docks[i]->minimumSizeHint().width()));
            widths[i] -= reduction;
            remaining -= reduction;
        }
        if (!docks.empty())
            resizeDocks(docks, widths, Qt::Horizontal);
    }
    joined_dock_widths_.clear();
    joined_calculator_width_ = 0;
}

void CalculatorWindow::set_rotation(int target, int degrees) {
    if (target < 0 || target >= int(rotations_.size()) || degrees < 0 || degrees >= 360 ||
        degrees % 90 != 0 || (target != 0 && !split_display_))
        return;
    release_inputs();
    rotations_[std::size_t(target)] = degrees;
    if (target == 0 && split_display_) {
        rotations_[1] = degrees;
        rotations_[2] = degrees;
    }
    apply_rotations();
}

void CalculatorWindow::apply_rotations() {
    auto* face = calculator_ ? dynamic_cast<Faceplate*>(calculator_->findChild<QWidget*>(
                                   QStringLiteral("calculator-body")))
                             : nullptr;
    if (face)
        face->set_rotation(split_display_ ? rotations_[2] : rotations_[0]);
    if (screen_)
        screen_->set_rotation(face ? rotations_[0] : 0);
    if (dock_screen_) {
        dock_screen_->set_rotation(rotations_[1]);
        dock_screen_->setMinimumSize(rotations_[1] % 180 ? QSize(128, 256) : QSize(256, 128));
    }
    for (std::size_t i = 0; i < rotation_menus_.size(); ++i) {
        if (!rotation_menus_[i])
            continue;
        rotation_menus_[i]->setEnabled((i == 1 || face) && (i == 0 || split_display_));
        for (auto* entry : rotation_menus_[i]->actions())
            entry->setChecked(entry->data().toInt() == rotations_[i]);
    }
}

void CalculatorWindow::sync_calculator_docks() {
    const QScopedValueRollback guard(changing_split_, true);
    const bool separate = split_display_ && observation().loaded;
    pages_->setVisible(!separate);
    for (auto* dock : {lcd_dock_, keypad_dock_}) {
        if (!separate && dock->isFloating())
            dock->setFloating(false);
        if (dock->isHidden() == separate)
            dock->setVisible(separate);
    }
    // Give the keypad most of the initial vertical column, leaving enough
    // room for the 2:1 LCD. Never override a layout the user has rearranged.
    if (separate && split_layout_needs_sizing_) {
        split_layout_needs_sizing_ = false;
        resizeDocks({lcd_dock_, keypad_dock_}, {180, 440}, Qt::Vertical);
    }
}

void CalculatorWindow::set_host_bindings(HostBindings bindings) {
    if (!valid_host_bindings(bindings))
        throw Fault("Invalid host bindings");
    release_inputs();
    bindings_ = std::move(bindings);
}

void CalculatorWindow::apply_lcd_palette() {
    auto palette = display_.current();
    const auto observed = observation();
    const bool powered = observed.loaded && observed.lcd_enabled && !observed.deep_standby;
    if (observed.profile.id == fx_sh3_slim_boot.id)
        palette.backlit = observed.slim_backlight;
    if (!powered)
        palette.backlit = false;
    last_slim_backlight_ = observed.slim_backlight;
    screen_->set_palette(palette);
    if (dock_screen_)
        dock_screen_->set_palette(palette);
    if (backlight_action_) {
        backlight_action_->setEnabled(powered);
        backlight_action_->setChecked(palette.backlit);
    }
    last_lcd_powered_ = powered;
}

void CalculatorWindow::refresh_backlight() {
    refresh_backlight(observation());
}

void CalculatorWindow::refresh_backlight(const RuntimeObservation& observed) {
    const bool powered = observed.loaded && observed.lcd_enabled && !observed.deep_standby;
    if (powered != last_lcd_powered_ || last_slim_backlight_ != observed.slim_backlight) {
        if (!powered) {
            shift_pending_ = false;
            display_.backlight_enabled = false;
        }
        apply_lcd_palette();
    }
}

void CalculatorWindow::select_lcd_palette(const QString& id) {
    if (!display_.select(id))
        return;
    apply_lcd_palette();
    if (!test_mode_)
        save_display_preferences(display_, false);
}

void CalculatorWindow::toggle_backlight() {
    const auto observed = observation();
    if (!observed.loaded || !observed.lcd_enabled || observed.deep_standby) {
        apply_lcd_palette();
        return;
    }
    if (observed.profile.id == fx_sh3_slim_boot.id) {
        if (!script_locked() && !storage_dialog_active_ && !import_future_)
            runtime_.call([](Session& session) { session.machine().key("LIGHT"); });
        apply_lcd_palette();
        return;
    }
    display_.toggle_backlight();
    apply_lcd_palette();
    if (!test_mode_)
        save_display_preferences(display_, false);
}

void CalculatorWindow::rebuild_display_menu() {
    if (!test_mode_) {
        display_.custom = load_display_preferences().custom;
        if (!display_.select(display_.selected))
            (void)display_.select(QStringLiteral("green"));
        apply_lcd_palette();
    }
    display_menu_->clear();
    for (const auto& palette : display_.palettes()) {
        auto label = palette.name;
        label.replace(QStringLiteral("&"), QStringLiteral("&&"));
        auto* action = display_menu_->addAction(
            label, this, [this, id = palette.id] { select_lcd_palette(id); });
        action->setCheckable(true);
        action->setChecked(palette.id == display_.selected);
    }
    display_menu_->addSeparator();
    display_menu_->addAction(ui("Manage color schemes…"), this, [this] { manage_palettes(); });
}

void CalculatorWindow::manage_palettes() {
    auto staged = display_;
    if (!test_mode_) {
        // Another window may have edited the saved palette library.
        staged.custom = load_display_preferences().custom;
        if (!staged.select(display_.selected))
            (void)staged.select(QStringLiteral("green"));
    }
    if (!manage_display_palettes(this, staged, observation().lcd)) {
        if (!test_mode_) {
            display_.custom = load_display_preferences().custom;
            if (!display_.select(display_.selected))
                (void)display_.select(QStringLiteral("green"));
            apply_lcd_palette();
        }
        return;
    }
    display_ = std::move(staged);
    apply_lcd_palette();
    if (!test_mode_)
        save_display_preferences(display_, true);
}

void CalculatorWindow::select_manual_skin(const QString& path) {
    install_skin(path);
    automatic_skin_ = false;
    update_skin_checks();
    if (!test_mode_) {
        AppSettings settings;
        settings.setValue(QStringLiteral("window/auto-skin"), false);
        settings.setValue(QStringLiteral("window/skin"), path);
    }
}
void CalculatorWindow::apply_rom_skin() {
    if (!observation().loaded)
        return;
    const auto match =
        match_rom_skin(rom_identity_, source_,
                       test_mode_ ? std::string{} : acquired_rom_family(rom_identity_.sha256));
    if (match.path != skin_path_)
        install_skin(match.path);
    update_skin_checks();
}
void CalculatorWindow::use_automatic_skin() {
    if (import_future_ || storage_dialog_active_)
        throw Fault(ui("Storage operation in progress").toStdString());
    apply_rom_skin();
    automatic_skin_ = true;
    update_skin_checks();
    if (!test_mode_) {
        AppSettings settings;
        settings.setValue(QStringLiteral("window/auto-skin"), true);
        if (!rom_identity_.sha256.empty())
            settings.remove(QStringLiteral("skins/rom/") +
                            QString::fromStdString(rom_identity_.sha256));
    }
}
void CalculatorWindow::update_skin_checks() {
    if (auto* menu = findChild<QMenu*>(QStringLiteral("skin-menu"))) {
        for (auto* item : menu->findChildren<QAction*>())
            if (item != auto_skin_action_ && item->isCheckable() && item->data().isValid())
                item->setChecked(!automatic_skin_ && item->data().toString() == skin_path_);
    }
    if (auto_skin_action_)
        auto_skin_action_->setChecked(automatic_skin_);
}

void CalculatorWindow::apply_status_order(const QStringList& order) {
    QStringList actual;
    auto all = order;
    for (const auto& name : status_order_)
        if (!all.contains(name))
            all.push_back(name);
    for (const auto& name : all) {
        auto* label = findChild<QLabel*>(name);
        if (!label || !status_order_.contains(name) || actual.contains(name))
            continue;
        const bool visible = !label->isHidden();
        statusBar()->removeWidget(label);
        statusBar()->addPermanentWidget(label);
        label->setVisible(visible);
        actual.push_back(name);
    }
    status_order_ = actual;
}

void CalculatorWindow::build_actions() {
    const auto menu = [this](const char* name) {
        return caption(menuBar()->addMenu(QString{}), name);
    };
    const auto submenu = [](QMenu* parent, const char* name) {
        return caption(parent->addMenu(QString{}), name);
    };
    const auto action = [this](QMenu* parent, const char* name, auto callback) {
        return caption(parent->addAction(QString{}, this, callback), name);
    };
    const auto icon = [this](QAction* item, QStyle::StandardPixmap pixmap) {
        item->setIcon(style()->standardIcon(pixmap));
        return item;
    };
    auto* toolbar = caption(addToolBar(QString{}), "Emulation");
    toolbar->setObjectName(QStringLiteral("emulation-toolbar"));
    toolbar->setMovable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    auto* file = menu("&File");
    auto* open =
        icon(action(file, "&Open ROM…", [this] { choose_open(); }), QStyle::SP_DialogOpenButton);
    open->setShortcut(QKeySequence::Open);
    toolbar->addAction(open);
    icon(action(file, "ROM wizard…", [this] { rom_wizard(); }), QStyle::SP_FileDialogContentsView)
        ->setObjectName(QStringLiteral("rom-wizard"));
    rom_information_action_ = action(file, "ROM information…", [this] { rom_information(); });
    rom_information_action_->setIcon(menu_art(palette(), MenuArt::device));
    rom_information_action_->setObjectName(QStringLiteral("rom-information"));
    action(file, "New &window", [this] { new_window(false); })->setShortcut(QKeySequence::New);
    recent_menu_ = submenu(file, "Recent ROMs");
    connect(recent_menu_, &QMenu::aboutToShow, this, [this] { rebuild_recent(); });
    file->addSeparator();
    save_action_ = action(file, "Export &flash…", [this] { save_flash(); });
    save_action_->setIcon(menu_art(palette(), MenuArt::flash));
    save_action_->setShortcut(QKeySequence::SaveAs);
    file->addSeparator();
    auto* preferences_action = action(file, "Preferences…", [this] { preferences(); });
    QPixmap gear(24, 24);
    gear.fill(Qt::transparent);
    {
        QPainter p(&gear);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(12, 12);
        p.setPen(Qt::NoPen);
        p.setBrush(palette().color(QPalette::ButtonText));
        for (int i = 0; i < 8; ++i) {
            p.drawRoundedRect(QRectF(-2, -11, 4, 6), 1, 1);
            p.rotate(45);
        }
        p.drawEllipse(QRectF(-8, -8, 16, 16));
        p.setCompositionMode(QPainter::CompositionMode_Clear);
        p.drawEllipse(QRectF(-3.5, -3.5, 7, 7));
    }
    preferences_action->setIcon(QIcon(gear));
    preferences_action->setObjectName(QStringLiteral("preferences-action"));
    preferences_action->setShortcut(QKeySequence::Preferences);
    toolbar->addAction(preferences_action);
    file->addSeparator();
    icon(action(file, "&Close window", [this] { close(); }), QStyle::SP_DialogCloseButton)
        ->setShortcut(QKeySequence::Close);

    auto* emulation = menu("&Emulation");
    run_action_ = action(emulation, "Run", [this] { set_running(!observation().running); });
    run_action_->setObjectName(QStringLiteral("run-action"));
    run_action_->setShortcut(QKeySequence(QStringLiteral("Ctrl+P")));
    step_action_ =
        icon(action(emulation, "Step", [this] { step_once(); }), QStyle::SP_MediaSkipForward);
    step_action_->setObjectName(QStringLiteral("step-action"));
    hint(step_action_, "One scheduler-cycle budget; delayed branches can execute a slot.");
    step_action_->setShortcut(QKeySequence(QStringLiteral("Ctrl+T")));
    reset_action_ =
        icon(action(emulation, "Reset", [this] { restart(); }), QStyle::SP_BrowserReload);
    reset_action_->setShortcut(QKeySequence(QStringLiteral("Ctrl+R")));
    exit_exam_action_ =
        icon(action(emulation, "Exit examination mode", [this] { exit_examination_mode(); }),
             QStyle::SP_DialogApplyButton);
    exit_exam_action_->setObjectName(QStringLiteral("exit-exam"));
    release_keys_action_ = action(emulation, "Release keys", [this] {
        release_inputs();
        runtime_.call([](Session& session) { session.machine().key("", "release-all"); });
        refresh();
    });
    battery_action_ = action(emulation, "Battery…", [this] { edit_battery(); });
    battery_action_->setIcon(menu_art(palette(), MenuArt::battery));
    battery_action_->setObjectName(QStringLiteral("battery-input"));
    emulation->addSeparator();
    state_save_action_ = action(emulation, "Save &state…", [this] { save_state(); });
    state_save_action_->setIcon(menu_art(palette(), MenuArt::save_state));
    state_save_action_->setShortcut(QKeySequence::Save);
    state_save_action_->setObjectName(QStringLiteral("state-save"));
    state_load_action_ = action(emulation, "&Load state…", [this] { load_state(); });
    state_load_action_->setIcon(menu_art(palette(), MenuArt::load_state));
    state_load_action_->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
    state_load_action_->setObjectName(QStringLiteral("state-load"));
    state_fork_action_ = action(emulation, "Clone running calculator", [this] { fork_window(); });
    hint(state_fork_action_, "Open an independent copy including RAM, CPU and virtual flash.");
    state_fork_action_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+N")));
    state_fork_action_->setObjectName(QStringLiteral("state-fork"));
    duplicate_action_ =
        action(emulation, "New calculator from current flash", [this] { new_window(true); });
    hint(duplicate_action_, "Cold boot a new window with a copy of the current virtual flash.");
    toolbar->addSeparator();
    toolbar->addAction(run_action_);
    toolbar->addAction(step_action_);
    toolbar->addAction(reset_action_);
    toolbar->addSeparator();
    speed_ = new QComboBox(toolbar);
    speed_->setObjectName(QStringLiteral("emulation-speed"));
    for (int percent : {25, 50, 75, 100, 125, 150, 175, 200, 250, 300, 350, 400})
        speed_->addItem(QStringLiteral("x%1").arg(percent / 100.0, 0, 'f', percent % 50 ? 2 : 1),
                        percent);
    speed_->setCurrentIndex(speed_->findData(100));
    hint(speed_, "Target model-clock speed (host performance may limit it)");
    toolbar->addWidget(speed_);
    connect(speed_, &QComboBox::currentIndexChanged, this, [this](int) {
        if (!import_future_ && !storage_dialog_active_) {
            runtime_.set_speed(speed_->currentData().toUInt());
            if (observation().loaded)
                target_status_->setText(ui("Target %1").arg(speed_->currentText()));
        }
    });

    auto* view = menu("&View");
    view->setObjectName(QStringLiteral("view-menu"));
    backlight_action_ = action(view, "Backlight", [this] { toggle_backlight(); });
    backlight_action_->setObjectName(QStringLiteral("backlight-action"));
    backlight_action_->setCheckable(true);
    hint(backlight_action_, "Toggle backlight (SHIFT, then OPTN)");
    view->addSeparator();
    split_action_ = action(view, "Separate LCD and keypad",
                           [this] { set_split_display(split_action_->isChecked()); });
    split_action_->setObjectName(QStringLiteral("split-display"));
    split_action_->setCheckable(true);
    rotation_menus_ = {submenu(view, "Rotation"), submenu(view, "LCD rotation"),
                       submenu(view, "Keypad rotation")};
    const std::array<const char*, 3> menu_names{"rotation-menu", "lcd-rotation-menu",
                                                "keypad-rotation-menu"};
    for (int target = 0; target < 3; ++target) {
        auto* rotation_menu = rotation_menus_[std::size_t(target)];
        rotation_menu->setObjectName(QString::fromLatin1(menu_names[std::size_t(target)]));
        auto* group = new QActionGroup(rotation_menu);
        for (int degrees : {0, 90, 180, 270}) {
            auto* item = rotation_menu->addAction(
                QStringLiteral("%1°").arg(degrees), this,
                [this, target, degrees] { set_rotation(target, degrees); });
            item->setData(degrees);
            item->setCheckable(true);
            group->addAction(item);
        }
    }
    apply_rotations();
    view->addSeparator();
    display_menu_ = submenu(view, "Monochrome LCD colors");
    display_menu_->setObjectName(QStringLiteral("lcd-colors-menu"));
    connect(display_menu_, &QMenu::aboutToShow, this, [this] { rebuild_display_menu(); });
    auto* skins = submenu(view, "Skin");
    skins->setObjectName(QStringLiteral("skin-menu"));
    auto_skin_action_ = action(skins, "Automatic (match ROM)", [this] {
        try {
            use_automatic_skin();
        } catch (const std::exception& error) {
            QMessageBox::critical(this, ui("Skin refused"), localized_error(error.what()));
            update_skin_checks();
        }
    });
    auto_skin_action_->setObjectName(QStringLiteral("automatic-skin"));
    auto_skin_action_->setCheckable(true);
    skins->addSeparator();

    const auto add_skin = [&](QMenu* group, const char* label, const char* path) {
        auto* item = action(group, label, [this, path] {
            try {
                select_manual_skin(QString::fromLatin1(path));
                update_skin_checks();
            } catch (const std::exception& error) {
                QMessageBox::critical(this, ui("Skin refused"), localized_error(error.what()));
                update_skin_checks();
            }
        });
        item->setCheckable(true);
        item->setData(QString::fromLatin1(path));
    };
    const auto presets = builtin_skins();
    for (const auto generation : skin_generations) {
        auto* group = submenu(skins, skin_generation_source(generation));
        group->setObjectName(QStringLiteral("skin-generation-") + QString::number(int(generation)));
        std::vector<const BuiltinSkin*> models;
        for (const auto& preset : presets)
            if (preset.generation == generation)
                models.push_back(&preset);
        std::ranges::stable_sort(models, [](const auto* lhs, const auto* rhs) {
            return std::string_view(lhs->menu_model) < rhs->menu_model;
        });
        group->setEnabled(!models.empty());
        QMenu* model_menu = nullptr;
        std::string_view previous_model;
        for (const auto* preset : models) {
            const std::string_view model(preset->menu_model);
            if (model != previous_model) {
                previous_model = model;
                model_menu = *preset->menu_finish
                                 ? group->addMenu(QString::fromLatin1(preset->menu_model))
                                 : nullptr;
            }
            add_skin(model_menu ? model_menu : group,
                     model_menu ? preset->menu_finish : preset->menu_model, preset->path);
        }
    }
    connect(skins, &QMenu::aboutToShow, this, [this] { update_skin_checks(); });
    skins->addSeparator();
    action(skins, "Manage skins…", [this] {
        manage_skins();
    })->setObjectName(QStringLiteral("manage-skins"));
    auto* shortcuts = submenu(view, "Keyboard shortcuts");
    shortcuts->setObjectName(QStringLiteral("hotkey-menu"));
    connect(shortcuts, &QMenu::aboutToShow, this,
            [this, shortcuts] { rebuild_hotkey_menu(shortcuts); });
    rebuild_hotkey_menu(shortcuts);
    view->addSeparator();
    layout_menu_ = submenu(view, "Layouts");
    layout_menu_->setObjectName(QStringLiteral("layout-menu"));
    connect(layout_menu_, &QMenu::aboutToShow, this, [this] { rebuild_layout_menu(); });
    rebuild_layout_menu();

    auto* tools = menu("&Tools");
    screenshot_action_ = action(tools, "Save &screenshot…", [this] { save_screen(); });
    screenshot_action_->setObjectName(QStringLiteral("save-lcd-picture"));
    screenshot_action_->setIcon(menu_art(palette(), MenuArt::screenshot));
    copy_action_ = action(tools, "Copy LCD to clipboard",
                          [this] { QApplication::clipboard()->setImage(rendered()); });
    copy_action_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+C")));
    gif_action_ = action(tools, "Record LCD GIF…", [this] { toggle_gif(); });
    gif_action_->setIcon(menu_art(palette(), MenuArt::film));
    gif_action_->setObjectName(QStringLiteral("record-gif"));
    tools->setObjectName(QStringLiteral("tools-menu"));
    tools->addSeparator();
    build_script_menu(submenu(tools, "Lua scripts"));
    tools->addSeparator();
    auto* program_editor = action(tools, "Program editor…", [this] { open_program_editor(); });
    program_editor->setIcon(editor_icon(palette(), ToolIcon::program));
    program_editor->setObjectName(QStringLiteral("program-editor"));

    auto* storage = menu("&Storage and connectivity");
    storage->setObjectName(QStringLiteral("storage-menu"));
    import_action_ = action(storage, "&Import files…", [this] { import_files(); });
    import_action_->setIcon(menu_art(palette(), MenuArt::import_files));
    import_action_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+I")));
    msc_mount_action_ =
        icon(action(storage, "Mount storage to system…", [this] { mount_storage(); }),
             QStyle::SP_DriveHDIcon);
    msc_mount_action_->setObjectName(QStringLiteral("msc-mount"));
    storage->addSeparator();
    auto* card = submenu(storage, "SD card");
    card->setObjectName(QStringLiteral("sd-menu"));
    card->setIcon(sd_card_icon());
    sd_create_action_ =
        action(card, "Create formatted SD card", [this] { change_sd(SdAction::create); });
    sd_attach_action_ = action(card, "Insert SD image…", [this] { change_sd(SdAction::direct); });
    sd_readonly_action_ =
        action(card, "Insert read-only SD image…", [this] { change_sd(SdAction::readonly); });
    card->addSeparator();
    sd_import_action_ =
        action(card, "Import files to SD card…", [this] { storage_panel_->import_sd_root(); });
    sd_import_action_->setObjectName(QStringLiteral("sd-import-files"));
    sd_mount_action_ = action(card, "Mount SD card to system…", [this] { mount_sd(); });
    sd_mount_action_->setObjectName(QStringLiteral("sd-mount"));
    sd_export_action_ = action(card, "Export SD image…", [this] { (void)save_sd(); });
    sd_eject_action_ = action(card, "Eject SD card", [this] { change_sd(SdAction::eject); });
    card->addSeparator();
    action(card, "Convert SD image…", [this] {
        convert_sd_image();
    })->setObjectName(QStringLiteral("sd-convert"));
    sd_create_action_->setObjectName(QStringLiteral("sd-create"));
    sd_attach_action_->setObjectName(QStringLiteral("sd-attach"));
    sd_export_action_->setObjectName(QStringLiteral("sd-export"));
    sd_eject_action_->setObjectName(QStringLiteral("sd-eject"));

    storage->addSeparator();
    auto* serial = submenu(storage, "3Pin serial link");
    serial_connect_action_ =
        action(serial, "Connect virtual cable…", [this] { choose_serial_peer(); });
    serial_connect_action_->setObjectName(QStringLiteral("serial-connect"));
    host_serial_action_ = action(serial, "Connect physical port…", [this] {
        bool ok = false;
#ifdef _WIN32
        const auto example = QStringLiteral("COM3");
#else
        const auto example = QStringLiteral("/dev/ttyUSB0");
#endif
        const auto path = input_name(this, ui("Connect physical port…"),
                                     ui("Serial port (COM or TTY)"), example, &ok)
                              .trimmed();
        if (ok && !path.isEmpty()) {
            try {
                connect_host_serial(path);
            } catch (const std::exception& error) {
                report_error(localized_error(error.what()));
            }
        }
    });
    host_serial_action_->setObjectName(QStringLiteral("serial-connect-host"));
    serial_disconnect_action_ = action(serial, "Disconnect cable", [this] { disconnect_serial(); });
    serial_disconnect_action_->setObjectName(QStringLiteral("serial-disconnect"));

    auto* help = menu("&Help");
    help->setObjectName(QStringLiteral("help-menu"));
    icon(action(help, "User manual", [this] { show_manual(); }), QStyle::SP_DialogHelpButton)
        ->setObjectName(QStringLiteral("user-manual"));
    help->addSeparator();
    icon(action(help, "About Emu98", [this] { show_about(this); }),
         QStyle::SP_MessageBoxInformation)
        ->setObjectName(QStringLiteral("about-emu98"));
    action(help, "About Qt", [] { QApplication::aboutQt(); });
    const auto status = [this](const char* name) {
        auto* label = new QLabel(this);
        label->setObjectName(QString::fromLatin1(name));
        label->setTextFormat(Qt::PlainText);
        statusBar()->addPermanentWidget(label);
        status_order_.push_back(label->objectName());
        return label;
    };
    model_status_ = status("status-cpu");
    profile_status_ = status("status-profile");
    rom_status_ = status("status-rom");
    firmware_status_ = status("status-firmware");
    pc_status_ = status("status-pc");
    display_status_ = status("status-lcd");
    keyboard_status_ = status("status-keyboard");
    sd_status_ = status("status-sd");
    debug_status_ = status("status-breakpoints");
    target_status_ = status("status-target-speed");
    speed_status_ = status("status-speed");
    battery_status_ = status("status-battery");
    serial_status_ = status("status-serial");
    serial_status_->hide();
    rom_status_->hide();
    firmware_status_->hide();
    pc_status_->hide();
    for (auto* extra :
         {display_status_, keyboard_status_, sd_status_, debug_status_, target_status_})
        extra->hide();
}

class GifPanel final : public QWidget {
  public:
    GifPanel(QDockWidget* dock, QAction* action) : QWidget(dock) {
        auto* layout = new QVBoxLayout(this);
        auto* controls = new QHBoxLayout;
        auto* button = new QToolButton(this);
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setObjectName("gif-record-toggle");
        controls->addWidget(button);
        elapsed_ = new QLabel(this);
        elapsed_->setObjectName("gif-elapsed");
        auto clock_font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        clock_font.setBold(true);
        elapsed_->setFont(clock_font);
        controls->addWidget(elapsed_, 1, Qt::AlignRight | Qt::AlignVCenter);
        layout->addLayout(controls);
        preview_ = new QLabel(this);
        preview_->setObjectName("gif-preview");
        preview_->setAlignment(Qt::AlignCenter);
        preview_->hide();
        layout->addWidget(preview_);
        format_ = new QLabel(this);
        format_->setAlignment(Qt::AlignCenter);
        layout->addWidget(format_);
        file_ = new QLineEdit(this);
        file_->setObjectName("gif-output");
        file_->setReadOnly(true);
        file_->setAccessibleName(ui("File name"));
        progress_ = new QProgressBar(this);
        progress_->setObjectName("gif-progress");
        progress_->setTextVisible(false);
        progress_->setRange(0, 1000);
        layout->addWidget(progress_);
        summary_ = new QLabel(this);
        summary_->setObjectName("gif-frames");
        summary_->setWordWrap(true);
        layout->addWidget(summary_);
        layout->addWidget(file_);
        layout->addStretch();
        clear();
    }

    void set_path(const QString& path) {
        const auto native = QDir::toNativeSeparators(path);
        file_->setText(native);
        file_->setToolTip(native);
    }
    void clear() {
        file_->clear();
        file_->setToolTip({});
        progress_->setValue(0);
        preview_->clear();
        preview_->hide();
        format_->clear();
        elapsed_->setText("0:00");
        summary_->clear();
    }
    void sample(const LcdGif& gif, qint64 seconds, const QImage& image, int scale, int delay) {
        if (!image.isNull() && isVisible()) {
            if (last_frame_ != image.cacheKey() || preview_->isHidden()) {
                last_frame_ = image.cacheKey();
                preview_->setPixmap(pixels::preview(image, QSize(256, 128), devicePixelRatioF()));
                preview_->show();
            }
            format_->setText(QStringLiteral("%1 x %2 px   %3 fps")
                                 .arg(image.width() * scale)
                                 .arg(image.height() * scale)
                                 .arg(100.0 / delay, 0, 'g', 3));
        }
        elapsed_->setText(
            QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0')));
        // Identical samples are coalesced. Show actual encoded frames and
        // whichever resource will run out first (duration, frames or bytes).
        const auto used = std::max({seconds / 300.0, double(gif.frames()) / LcdGif::frame_limit,
                                    double(gif.size()) / LcdGif::byte_limit});
        progress_->setValue(std::min(qRound(1000 * used), 1000));
        summary_->setText(ui("%1 / %2 frames, %3 / 64 MiB")
                              .arg(gif.frames())
                              .arg(LcdGif::frame_limit)
                              .arg(double(gif.size()) / 1048576.0, 0, 'f', 2));
        progress_->setToolTip(
            ui("GIF %1 s / %2 frames left").arg(seconds).arg(gif.remaining_frames()));
    }

  private:
    QLabel *elapsed_, *preview_, *format_;
    qint64 last_frame_ = 0;
    QLineEdit* file_;
    QProgressBar* progress_;
    QLabel* summary_;
};

void CalculatorWindow::build_docks() {
    gif_dock_ = caption(new QDockWidget(this), "GIF recording");
    gif_dock_->setObjectName("gif-dock");
    gif_panel_ = new GifPanel(gif_dock_, gif_action_);
    set_scrollable_debug_page(gif_dock_, gif_panel_);
    addDockWidget(Qt::RightDockWidgetArea, gif_dock_);
    gif_dock_->hide();

    registers_dock_ = caption(new QDockWidget(this), "CPU registers");
    registers_dock_->setObjectName(QStringLiteral("registers-dock"));
    auto* reg_page = new QWidget(registers_dock_);
    auto* reg_layout = new QVBoxLayout(reg_page);
    registers_ = readout(reg_page, QStringLiteral("registers-view"));
    reg_layout->addWidget(registers_, 1);
    auto* edit_reg = caption(new QPushButton(reg_page), "Edit register…");
    edit_reg->setObjectName(QStringLiteral("debug-edit-register"));
    reg_layout->addWidget(edit_reg);
    connect(edit_reg, &QPushButton::clicked, this, [this] { debug_edit_register(); });
    breakpoints_dock_ = caption(new QDockWidget(this), "Breakpoints");
    breakpoints_dock_->setObjectName(QStringLiteral("breakpoints-dock"));
    auto* break_page = new QWidget(breakpoints_dock_);
    auto* break_layout = new QVBoxLayout(break_page);
    auto* break_row = new QHBoxLayout;
    breakpoint_address_ = new QLineEdit(break_page);
    breakpoint_address_->setObjectName(QStringLiteral("breakpoint-address"));
    placeholder(breakpoint_address_, "Hex address");
    auto* set = caption(new QPushButton(break_page), "Add");
    hint(set, "Add instruction breakpoint");
    set->setObjectName(QStringLiteral("breakpoint-set"));
    auto* clear = caption(new QPushButton(break_page), "Clear all");
    clear->setObjectName(QStringLiteral("breakpoint-clear"));
    break_row->addWidget(breakpoint_address_);
    break_row->addWidget(set);
    break_row->addWidget(clear);
    break_layout->addLayout(break_row);
    breakpoint_condition_ = new QLineEdit(break_page);
    breakpoint_condition_->setObjectName(QStringLiteral("breakpoint-condition"));
    placeholder(breakpoint_condition_, "Condition (optional), e.g. R0 == 5");
    break_layout->addWidget(breakpoint_condition_);
    connect(breakpoint_condition_, &QLineEdit::returnPressed, this,
            [this] { configure_breakpoint(); });
    auto* list_row = new QHBoxLayout;
    breakpoint_list_ = new QComboBox(break_page);
    breakpoint_list_->setObjectName(QStringLiteral("breakpoint-list"));
    hint(breakpoint_list_, "Instruction breakpoints");
    auto* remove = caption(new QPushButton(break_page), "Remove");
    remove->setObjectName(QStringLiteral("breakpoint-remove"));
    list_row->addWidget(breakpoint_list_, 1);
    list_row->addWidget(remove);
    break_layout->addLayout(list_row);
    connect(remove, &QPushButton::clicked, this, [this] {
        if (observation().loaded && breakpoint_list_->currentIndex() >= 0) {
            const auto address = breakpoint_list_->currentData().toUInt();
            const bool conditional = breakpoint_list_->currentData(Qt::UserRole + 1).toBool();
            runtime_.call([address, conditional](Session& session) {
                if (conditional)
                    session.machine().remove_conditional_breakpoint(address);
                else
                    session.machine().remove_breakpoint(address);
            });
            refresh();
        }
    });
    connect(set, &QPushButton::clicked, this, [this] { configure_breakpoint(); });
    connect(clear, &QPushButton::clicked, this, [this] {
        if (observation().loaded) {
            runtime_.call([](Session& session) {
                session.machine().clear_breakpoint();
                session.machine().clear_conditional_breakpoints();
            });
            refresh();
        }
    });
    break_layout->addStretch();
    set_scrollable_debug_page(breakpoints_dock_, break_page);
    addDockWidget(Qt::RightDockWidgetArea, breakpoints_dock_);
    breakpoints_dock_->hide();
    set_scrollable_debug_page(registers_dock_, reg_page);
    addDockWidget(Qt::RightDockWidgetArea, registers_dock_);

    memory_dock_ = caption(new QDockWidget(this), "Memory inspector");
    memory_dock_->setObjectName(QStringLiteral("memory-dock"));
    const auto inspector = build_memory_inspector(memory_dock_);
    memory_address_ = inspector.address;
    memory_count_ = inspector.count;
    memory_ = inspector.memory;
    watch_mode_ = inspector.watch_mode;
    auto* read = inspector.read;
    auto* pc = inspector.pc;
    auto* watch_add = inspector.watch_add;
    watchpoints_dock_ = caption(new QDockWidget(this), "Watchpoints");
    watchpoints_dock_->setObjectName(QStringLiteral("watchpoints-dock"));
    auto* watch_page = new QWidget(watchpoints_dock_);
    auto* watch_layout = new QVBoxLayout(watch_page);
    auto* watch_input = new QHBoxLayout;
    auto* watch_address = new QLineEdit(QStringLiteral("88000000"), watch_page);
    auto* watch_count = new QSpinBox(watch_page);
    watch_count->setRange(1, 4096);
    auto* watch_access = new QComboBox(watch_page);
    watch_access->addItem(QStringLiteral("R"), int(WatchAccess::read));
    watch_access->addItem(QStringLiteral("W"), int(WatchAccess::write));
    watch_access->addItem(QStringLiteral("RW"), int(WatchAccess::access));
    watch_access->setCurrentIndex(2);
    auto* watch_insert = caption(new QPushButton(watch_page), "Add");
    watch_input->addWidget(watch_address, 1);
    watch_input->addWidget(watch_count);
    watch_input->addWidget(watch_access);
    watch_input->addWidget(watch_insert);
    watch_layout->addLayout(watch_input);
    auto* watches = new QHBoxLayout;
    watch_list_ = new QComboBox(watch_page);
    watch_list_->setObjectName(QStringLiteral("watch-list"));
    hint(watch_list_, "Data watchpoints");
    auto* watch_remove = caption(new QPushButton(watch_page), "Remove");
    watch_remove->setObjectName(QStringLiteral("watch-remove"));
    auto* watch_clear = caption(new QPushButton(watch_page), "Clear all");
    watch_clear->setObjectName(QStringLiteral("watch-clear"));
    watches->addWidget(watch_list_, 1);
    watches->addWidget(watch_remove);
    watches->addWidget(watch_clear);
    watch_layout->addLayout(watches);
    watch_layout->addStretch();
    set_scrollable_debug_page(watchpoints_dock_, watch_page);
    addDockWidget(Qt::RightDockWidgetArea, watchpoints_dock_);
    watchpoints_dock_->hide();
    const auto can_edit_watch = [this] {
        return observation().loaded && !serial_connected() && !storage_dialog_active_ &&
               !import_future_;
    };
    connect(watch_add, &QPushButton::clicked, this, [this, can_edit_watch] {
        if (!can_edit_watch())
            return;
        try {
            const Watchpoint point{parse_address(memory_address_->text()),
                                   u32(memory_count_->value()),
                                   WatchAccess(watch_mode_->currentData().toInt())};
            runtime_.call([point](Session& session) { session.machine().add_watchpoint(point); });
            refresh();
        } catch (const std::exception& error) {
            report_error(localized_error(error.what()));
        }
    });
    connect(watch_insert, &QPushButton::clicked, this,
            [this, can_edit_watch, watch_address, watch_count, watch_access] {
                if (!can_edit_watch())
                    return;
                try {
                    const Watchpoint point{parse_address(watch_address->text()),
                                           u32(watch_count->value()),
                                           WatchAccess(watch_access->currentData().toInt())};
                    runtime_.call(
                        [point](Session& session) { session.machine().add_watchpoint(point); });
                    refresh();
                } catch (const std::exception& error) {
                    report_error(localized_error(error.what()));
                }
            });
    connect(watch_remove, &QPushButton::clicked, this, [this, can_edit_watch] {
        if (!can_edit_watch() || watch_list_->currentIndex() < 0)
            return;
        const auto index = std::size_t(watch_list_->currentIndex());
        try {
            runtime_.call(
                [index](Session& session) { session.machine().remove_watchpoint(index); });
            refresh();
        } catch (const std::exception& error) {
            report_error(localized_error(error.what()));
        }
    });
    connect(watch_clear, &QPushButton::clicked, this, [this, can_edit_watch] {
        if (can_edit_watch()) {
            runtime_.call([](Session& session) { session.machine().clear_watchpoints(); });
            refresh();
        }
    });
    connect(read, &QPushButton::clicked, this, [this] { inspect_memory(); });
    connect(memory_address_, &QLineEdit::returnPressed, this, [this] { inspect_memory(); });
    connect(pc, &QPushButton::clicked, this, [this] {
        if (observation().loaded) {
            memory_address_->setText(hex32(observation().cpu.pc));
            inspect_memory();
        }
    });
    splitDockWidget(registers_dock_, memory_dock_, Qt::Vertical);

    log_dock_ = caption(new QDockWidget(this), "Session log");
    log_dock_->setObjectName(QStringLiteral("log-dock"));
    log_ = readout(log_dock_, QStringLiteral("session-log"));
    // log_records_ owns the retention limit, including multiline entries.
    log_->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    log_->setMinimumWidth(0);
    log_dock_->setWidget(log_);
    addDockWidget(Qt::RightDockWidgetArea, log_dock_);
    tabifyDockWidget(memory_dock_, log_dock_);

    disassembly_dock_ = caption(new QDockWidget(this), "Disassembly");
    disassembly_dock_->setObjectName(QStringLiteral("disassembly-dock"));
    auto* code_page = new QWidget(disassembly_dock_);
    auto* code_layout = new QVBoxLayout(code_page);
    auto* code_row = new QHBoxLayout;
    disassembly_address_ = new QLineEdit(QStringLiteral("A0000000"), code_page);
    disassembly_address_->setObjectName(QStringLiteral("disassembly-address"));
    hint(disassembly_address_,
         "Hexadecimal address. Press Enter to jump or Esc to resume following the PC.");
    auto* go = caption(new QPushButton(code_page), "Go");
    go->setObjectName(QStringLiteral("disassembly-go"));
    follow_pc_ = caption(new QPushButton(code_page), "PC");
    follow_pc_->setObjectName(QStringLiteral("disassembly-follow-pc"));
    follow_pc_->setCheckable(true);
    follow_pc_->setChecked(true);
    hint(follow_pc_, "Follow PC; raw mapped memory, no TLB translation");
    code_row->addWidget(disassembly_address_, 1);
    code_row->addWidget(go);
    code_row->addWidget(follow_pc_);
    code_layout->addLayout(code_row);
    disassembly_ = readout(code_page, QStringLiteral("disassembly-view"));
    hint(
        disassembly_,
        "> current PC, * breakpoint, ? conditional breakpoint, + both. Unknown opcodes are .word.");
    code_layout->addWidget(disassembly_, 1);
    auto* debug_controls = new QWidget(code_page);
    debug_controls->setObjectName("disassembly-controls");
    auto* debug_row = new QHBoxLayout(debug_controls);
    debug_row->setContentsMargins(0, 0, 0, 0);
    auto* over = caption(new QPushButton(code_page), "Step over");
    auto* out = caption(new QPushButton(code_page), "Step out");
    auto* run_cursor = caption(new QPushButton(code_page), "Run to cursor");
    auto* toggle = caption(new QPushButton(code_page), "Toggle breakpoint");
    over->setObjectName(QStringLiteral("debug-step-over"));
    out->setObjectName(QStringLiteral("debug-step-out"));
    run_cursor->setObjectName(QStringLiteral("debug-run-to"));
    toggle->setObjectName(QStringLiteral("debug-toggle-breakpoint"));
    hint(toggle,
         "Toggle the ordinary breakpoint only. Remove conditions in the Breakpoints panel.");
    for (auto* button : {over, out, run_cursor, toggle})
        debug_row->addWidget(button);
    code_layout->addWidget(debug_controls);
    auto* notice =
        caption(new QLabel(code_page),
                "Disconnect the serial link to step, run to the cursor or change breakpoints.");
    notice->setObjectName("disassembly-link-notice");
    notice->setWordWrap(true);
    notice->hide();
    code_layout->addWidget(notice);
    connect(over, &QPushButton::clicked, this, [this] { debug_step_over(); });
    connect(out, &QPushButton::clicked, this, [this] { debug_step_out(); });
    const auto cursor_address = [this] {
        const auto line = disassembly_->textCursor().block().text();
        if (line.size() < 13 || line.at(2) != QLatin1Char(' '))
            throw Fault("Select an instruction in disassembly");
        return parse_address(line.mid(3, 8));
    };
    connect(run_cursor, &QPushButton::clicked, this, [this, cursor_address] {
        try {
            debug_run_to(cursor_address());
        } catch (const std::exception& e) {
            report_error(localized_error(e.what()));
        }
    });
    connect(toggle, &QPushButton::clicked, this, [this, cursor_address] {
        if (serial_connected() || storage_dialog_active_ || import_future_)
            return;
        try {
            const auto address = cursor_address();
            if (address & 1u)
                throw Fault("SuperH instruction breakpoints must be halfword-aligned");
            runtime_.call([address](Session& session) {
                auto& m = session.machine();
                const auto stops = m.breakpoints();
                if (std::ranges::find(stops, address) != stops.end())
                    m.remove_breakpoint(address);
                else
                    // Conditional stops are independent entries in the Breakpoints panel.
                    m.add_breakpoint(address);
            });
            refresh();
        } catch (const std::exception& e) {
            report_error(localized_error(e.what()));
        }
    });
    const auto jump = [this] {
        follow_pc_->setChecked(false);
        update_disassembly();
    };
    connect(go, &QPushButton::clicked, this, jump);
    connect(disassembly_address_, &QLineEdit::returnPressed, this, jump);
    connect(follow_pc_, &QPushButton::toggled, this, [this](bool) {
        disassembly_address_->setModified(false);
        disassembly_address_->deselect();
        update_disassembly();
    });
    set_scrollable_debug_page(disassembly_dock_, code_page);
    addDockWidget(Qt::RightDockWidgetArea, disassembly_dock_);
    tabifyDockWidget(memory_dock_, disassembly_dock_);
    connect(disassembly_dock_, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible)
            update_disassembly();
    });
    lcd_dock_ = caption(new QDockWidget(this), "LCD");
    lcd_dock_->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable |
                           QDockWidget::DockWidgetFloatable);
    lcd_dock_->setAllowedAreas(Qt::AllDockWidgetAreas);
    lcd_dock_->setObjectName(QStringLiteral("lcd-dock"));
    dock_screen_ = new Screen(load_skin(skin_path_), lcd_dock_, false);
    dock_screen_->setMinimumSize(256, 128);
    apply_lcd_palette();
    dock_screen_->present(observation());
    lcd_dock_->setWidget(dock_screen_);
    addDockWidget(Qt::LeftDockWidgetArea, lcd_dock_);
    keypad_dock_ = caption(new QDockWidget(this), "Keypad");
    keypad_dock_->setObjectName(QStringLiteral("keypad-dock"));
    keypad_dock_->setAllowedAreas(Qt::AllDockWidgetAreas);
    splitDockWidget(lcd_dock_, keypad_dock_, Qt::Vertical);
    lcd_dock_->hide();
    keypad_dock_->hide();

    storage_dock_ = caption(new QDockWidget(this), "Storage");
    storage_dock_->setObjectName(QStringLiteral("storage-dock"));
    storage_panel_ = new StoragePanel(
        runtime_, [this](bool busy, const QString& message) { storage_busy(busy, message); },
        [this](const QStringList& paths, std::string directory, bool main_memory) {
            if (paths.empty())
                import_files(std::move(directory), main_memory);
            else
                import_paths(paths, std::move(directory), main_memory);
        },
        [this] {
            memory_->clear();
            note(ui("Storage updated."));
        },
        storage_dock_);
    storage_panel_->on_program_open = [this](const QString& file) { open_program_editor(file); };
    connect(storage_dock_, &QDockWidget::topLevelChanged, storage_panel_,
            &StoragePanel::set_floating);
    storage_notice_.setSingleShot(true);
    connect(&storage_notice_, &QTimer::timeout, this, [this] {
        statusBar()->setToolTip({});
        if (!storage_dialog_active_ && !import_future_)
            refresh();
    });
    storage_panel_->on_status = [this](const QString& message) {
        if (message.isEmpty()) {
            if (storage_notice_.isActive()) {
                storage_notice_.stop();
                statusBar()->setToolTip({});
                if (!storage_dialog_active_ && !import_future_)
                    refresh();
            }
            return;
        }
        storage_notice_.start(7000);
        statusBar()->setToolTip(message.toHtmlEscaped());
        statusBar()->showMessage(message.simplified());
    };
    storage_panel_->set_mount_action(msc_mount_action_);
    storage_panel_->set_sd_actions(sd_create_action_, sd_attach_action_, sd_readonly_action_,
                                   sd_export_action_, sd_eject_action_, sd_mount_action_);
    set_scrollable_debug_page(storage_dock_, storage_panel_);
    addDockWidget(Qt::LeftDockWidgetArea, storage_dock_);
    storage_dock_->hide();
    auto* storage_menu = findChild<QMenu*>(QStringLiteral("storage-menu"));
    storage_action_ = storage_dock_->toggleViewAction();
    storage_action_->setObjectName(QStringLiteral("storage-action"));
    storage_action_->setIcon(style()->standardIcon(QStyle::SP_DirIcon));
    storage_menu->insertAction(storage_menu->actions().front(), storage_action_);
    connect(storage_action_, &QAction::triggered, this, [this](bool checked) {
        if (checked)
            browse_storage();
    });
    for (auto* dock : {registers_dock_, memory_dock_, log_dock_, disassembly_dock_})
        dock->hide();
    connect(registers_dock_, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible)
            update_registers();
    });
}

void CalculatorWindow::update_actions() {
    const auto observed = observation();
    const bool loaded = observed.loaded;
    for (auto* action :
         {run_action_, step_action_, reset_action_, import_action_, storage_action_, save_action_,
          screenshot_action_, copy_action_, duplicate_action_, state_save_action_,
          state_load_action_, state_fork_action_, release_keys_action_})
        action->setEnabled(loaded);
    rom_information_action_->setEnabled(loaded);
    const bool linked = serial_connected();
    const bool sh3 = loaded && observed.profile.architecture == CpuArchitecture::sh3;
    const bool giii = loaded && observed.profile.id == giii_sh4a_research.id;
    const bool storage_available = loaded && !linked && !import_future_ && !storage_dialog_active_;
    battery_action_->setEnabled(storage_available && observed.profile.battery_adc != 0);
    const bool card_available = storage_available && !giii;
    shown_sd_busy_ = observed.sd_busy;
    sd_import_action_->setEnabled(card_available && observed.sd_present && observed.sd_writable &&
                                  !observed.sd_busy);
    for (auto* action : {sd_create_action_, sd_attach_action_, sd_readonly_action_})
        action->setEnabled(card_available);
    sd_mount_action_->setEnabled(card_available && observed.sd_present && !observed.sd_busy &&
                                 !observed.examination_mode);
    sd_eject_action_->setEnabled(card_available && observed.sd_present);
    sd_export_action_->setEnabled(card_available && observed.sd_present && !observed.sd_busy);
    for (auto* action :
         {state_save_action_, state_load_action_, state_fork_action_, import_action_})
        action->setEnabled(loaded && !linked);
    state_fork_action_->setEnabled(loaded && !linked && !observed.sd_file_backed);
    const auto clone_hint =
        linked ? ui("Disconnect the link before cloning.")
        : observed.sd_file_backed
            ? ui("Eject the external SD image before cloning.")
            : ui("Open an independent copy including RAM, CPU and virtual flash.");
    state_fork_action_->setStatusTip(clone_hint);
    state_fork_action_->setToolTip(clone_hint);
    for (auto* action : {reset_action_, step_action_})
        action->setEnabled(loaded && !linked);
    storage_action_->setEnabled(storage_available);
    exit_exam_action_->setEnabled(storage_available && observed.examination_mode);
    msc_mount_action_->setEnabled(storage_available && observed.usb_mass_storage &&
                                  !observed.examination_mode);
    import_action_->setEnabled(storage_available && !observed.examination_mode);
    serial_connect_action_->setEnabled(storage_available);
    host_serial_action_->setEnabled(serial_connect_action_->isEnabled());
    serial_disconnect_action_->setEnabled(linked);
    storage_panel_->set_import_allowed(!linked, (observed.profile.id == gii_sh4a.id ||
                                                 observed.profile.id == giii_sh4a_research.id) &&
                                                    rom_identity_.board != BoardVariant::fd10_pro);
    storage_panel_->set_optimization_allowed(!observed.usb_mass_storage);
    storage_panel_->set_available(!linked && !import_future_ && !storage_dialog_active_);
    update_serial_status();
    refresh_backlight();
    update_skin_checks();
    update_gif_action();
    speed_->setEnabled(loaded && !linked);
    registers_dock_->widget()->setEnabled(loaded && !linked);
    breakpoints_dock_->widget()->setEnabled(loaded && !linked);
    watchpoints_dock_->widget()->setEnabled(loaded && !linked);
    if (debug_workspace_)
        debug_workspace_->update_available();
    memory_dock_->widget()->setEnabled(loaded);
    disassembly_dock_->widget()->setEnabled(loaded);
    disassembly_dock_->findChild<QWidget*>("disassembly-controls")->setEnabled(storage_available);
    disassembly_dock_->findChild<QLabel*>("disassembly-link-notice")->setVisible(linked);
    pages_->setCurrentIndex(loaded ? 1 : 0);
    static unsigned next_serial_window = 0;
    if (loaded && !serial_window_id_)
        serial_window_id_ = ++next_serial_window;
    update_activity();
    const auto processor =
        loaded ? QString::fromStdString(std::string(observed.profile.soc)) : QString{};
    // The board annotation otherwise crowds the run state out of a narrow status bar.
    model_status_->setText(giii ? processor.section(QStringLiteral(" ("), 0, 0) : processor);
    model_status_->setToolTip(model_status_->text());
    profile_status_->setText(loaded ? (giii  ? QStringLiteral("GIII (SH4A)")
                                       : sh3 ? QStringLiteral("SH3")
                                             : QStringLiteral("GII (SH4A)"))
                                    : QString{});
    profile_status_->setToolTip(
        loaded ? ui("Machine profile (candidate, not a verified retail model)") : QString{});
    rom_status_->setText(loaded ? QFileInfo(source_).fileName() : QString{});
    rom_status_->setToolTip(loaded ? source_ : QString{});
    firmware_status_->setText(
        loaded ? (!rom_identity_.os_version.empty()
                      ? QStringLiteral("OS %1").arg(identity_text(rom_identity_.os_version))
                      : ui("Unknown OS"))
               : QString{});

    storage_panel_->set_loaded(loaded);
    split_action_->setEnabled(loaded);
    auto_skin_action_->setEnabled(loaded && !import_future_ && !storage_dialog_active_);
    sync_calculator_docks();
    if (!loaded) {
        pc_status_->clear();
        for (auto* extra :
             {display_status_, keyboard_status_, sd_status_, debug_status_, target_status_})
            extra->clear();
        speed_status_->clear();
        battery_status_->clear();
    }
}

RuntimeObservation CalculatorWindow::observation() const {
    auto observed = runtime_.observation();
    if (serial_link_) {
        const auto link = serial_link_->observation();
        observed.running = link.running;
        observed.model_rate = link.model_rate;
        observed.fault = link.fault;
    }
    return observed;
}

void CalculatorWindow::choose_serial_peer() {
    const auto eligible = [this](CalculatorWindow* peer) {
        return peer && peer != this && peer->isVisible() && !peer->serial_connected() &&
               !peer->import_future_ && !peer->storage_dialog_active_ && peer->observation().loaded;
    };
    const auto identity = [](const CalculatorWindow& peer) {
        return QStringLiteral("%1 [%2]").arg(peer.windowTitle()).arg(peer.serial_window_id_);
    };
    QStringList choices;
    bool has_peer = false;
    for (auto* widget : QApplication::topLevelWidgets()) {
        auto* peer = dynamic_cast<CalculatorWindow*>(widget);
        if (peer && peer != this && peer->isVisible())
            has_peer = true;
        if (eligible(peer))
            choices.append(identity(*peer));
    }
    if (choices.isEmpty()) {
        QMessageBox::information(this, ui("3Pin serial link"),
                                 has_peer ? ui("Other calculators are busy or have no ROM loaded.")
                                          : ui("Open another calculator window first."));
        return;
    }
    bool ok = false;
    const auto choice = QInputDialog::getItem(this, ui("Connect virtual cable…"),
                                              ui("3Pin serial link"), choices, 0, false, &ok);
    if (!ok)
        return;
    try {
        // Resolve the ID again after the modal dialog; its peer may have closed.
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* peer = dynamic_cast<CalculatorWindow*>(widget);
            if (eligible(peer) && identity(*peer) == choice) {
                connect_serial(*peer);
                return;
            }
        }
        throw Fault("Serial peer no longer available");
    } catch (const std::exception& e) {
        QMessageBox::critical(this, ui("Serial link refused"), localized_error(e.what()));
    }
}

void CalculatorWindow::connect_serial(CalculatorWindow& peer) {
    if (&peer == this || serial_connected() || peer.serial_connected() || import_future_ ||
        peer.import_future_ || storage_dialog_active_ || peer.storage_dialog_active_ ||
        !observation().loaded || !peer.observation().loaded)
        throw Fault("Two unlinked calculator windows are required");
    const bool running = observation().running;
    const bool peer_running = peer.observation().running;
    set_running(false);
    peer.set_running(false);
    std::shared_ptr<SerialRuntimeLink> cable;
    try {
        for (auto* side : {this, &peer}) {
            const auto cause = side->runtime_.call([](Session& session) {
                const auto& m = session.machine();
                if (!m.debug_freezes().empty())
                    return ui("Frozen values");
                if (!m.watchpoints().empty())
                    return ui("Watchpoints");
                if (!m.breakpoints().empty() || !m.conditional_breakpoints().empty())
                    return ui("Breakpoints");
                return m.has_debug_stops() ? ui("Debugger") : QString{};
            });
            if (!cause.isEmpty())
                throw Fault(QStringLiteral("%1 [%2] - %3")
                                .arg(side->windowTitle())
                                .arg(side->serial_window_id_)
                                .arg(cause)
                                .toStdString());
        }
        cable = std::make_shared<SerialRuntimeLink>(runtime_, peer.runtime_);
    } catch (...) {
        set_running(running);
        peer.set_running(peer_running);
        throw;
    }
    serial_link_ = cable;
    peer.serial_link_ = std::move(cable);
    serial_left_ = true;
    peer.serial_left_ = false;
    serial_peer_ = &peer;
    peer.serial_peer_ = this;
    serial_link_->set_auto_acceleration(auto_accelerate_link_ || peer.auto_accelerate_link_);
    if (running && peer_running)
        serial_link_->start();
    reported_fault_.clear();
    peer.reported_fault_.clear();
    storage_panel_->invalidate();
    peer.storage_panel_->invalidate();
    update_actions();
    peer.update_actions();
    refresh();
    peer.refresh();
}

void CalculatorWindow::connect_host_serial(const QString& path) {
    if (serial_connected() || import_future_ || storage_dialog_active_ || !observation().loaded)
        throw Fault("An idle unlinked calculator is required");
    const bool running = observation().running;
    set_running(false);
    try {
        runtime_.connect_host_serial(path.toStdString(), auto_accelerate_link_);
    } catch (...) {
        set_running(running);
        throw;
    }
    storage_panel_->invalidate();
    update_actions();
    set_running(running);
}

void CalculatorWindow::detach_serial(bool update_self) {
    if (runtime_.observation().physical_serial) {
        runtime_.pause();
        runtime_.disconnect_host_serial();
        if (update_self) {
            release_inputs();
            storage_panel_->invalidate();
            update_actions();
            refresh();
        }
        return;
    }
    if (!serial_link_)
        return;
    serial_link_->pause();
    auto* peer = serial_peer_;
    serial_peer_ = nullptr;
    if (peer) {
        peer->serial_peer_ = nullptr;
        peer->serial_link_.reset();
    }
    serial_link_.reset();
    if (peer) {
        peer->release_inputs();
        peer->storage_panel_->invalidate();
        peer->update_actions();
        peer->refresh();
    }
    if (update_self) {
        release_inputs();
        storage_panel_->invalidate();
        update_actions();
        refresh();
    }
}

void CalculatorWindow::disconnect_serial() {
    const bool resume = serial_connected() && observation().running;
    auto* peer = serial_peer_;
    detach_serial(true);
    if (resume) {
        set_running(true);
        if (peer)
            peer->set_running(true);
    }
}

void CalculatorWindow::update_serial_status() {
    const auto observed = runtime_.observation();
    serial_status_->setVisible(show_serial_status_ && observed.serial_enabled);
    if (!observed.serial_enabled)
        return;
    serial_status_->setText(serial_connected() ? ui("3Pin connected") : ui("3Pin unplugged"));
    if (observed.physical_serial) {
        serial_status_->setText(
            QString::fromStdString(observed.physical_port) +
            (observed.physical_accelerated ? QStringLiteral("  ↑") : QString{}));
        serial_status_->setToolTip(ui("Sent: %1; received: %2; dropped: %3")
                                       .arg(qulonglong(observed.physical_stats.sent))
                                       .arg(qulonglong(observed.physical_stats.received))
                                       .arg(qulonglong(observed.physical_stats.dropped)));
        return;
    }
    if (serial_link_) {
        const auto link = serial_link_->observation();
        const auto& stats = link.stats;
        serial_status_->setText(
            ui("3Pin connected") +
            QStringLiteral(" (TX %1 / RX %2)")
                .arg(qulonglong(serial_left_ ? stats.left_to_right : stats.right_to_left))
                .arg(qulonglong(serial_left_ ? stats.right_to_left : stats.left_to_right)));
        serial_status_->setToolTip(
            ui("Sent: %1 (dropped: %2)\nReceived: %3 (dropped: %4)")
                .arg(qulonglong(serial_left_ ? stats.left_to_right : stats.right_to_left))
                .arg(qulonglong(serial_left_ ? stats.left_dropped : stats.right_dropped))
                .arg(qulonglong(serial_left_ ? stats.right_to_left : stats.left_to_right))
                .arg(qulonglong(serial_left_ ? stats.right_dropped : stats.left_dropped)));
    } else {
        serial_status_->setToolTip(ui("Connect a virtual cable to another calculator."));
    }
}

void CalculatorWindow::set_running(bool running) {
    resume_on_activation_ = false;
    if (script_running())
        return;
    if (import_future_ || storage_dialog_active_)
        return;
    if (serial_link_) {
        if (running) {
            serial_link_->start();
            reported_fault_.clear();
            if (serial_peer_)
                serial_peer_->reported_fault_.clear();
        } else {
            serial_link_->pause();
            release_inputs();
            if (serial_peer_)
                serial_peer_->release_inputs();
        }
        refresh();
        if (serial_peer_)
            serial_peer_->refresh();
        return;
    }
    const auto observed = observation();
    if (running && observed.loaded) {
        try {
            runtime_.start(speed_->currentData().toUInt());
            reported_fault_.clear();
        } catch (const std::exception& e) {
            note(localized_error(e.what()));
        }
    } else {
        runtime_.pause();
        release_inputs();
    }
    refresh();
}

void CalculatorWindow::advance(u64 cycles) {
    if (storage_dialog_active_ || import_future_)
        return;
    if (serial_link_) {
        set_running(false);
        serial_link_->advance(cycles);
        refresh();
        if (serial_peer_)
            serial_peer_->refresh();
        return;
    }
    if (runtime_.observation().physical_serial)
        throw Fault("Disconnect physical serial before manual execution");
    runtime_.pause();
    runtime_.call([cycles](Session& session) { session.run(cycles); });
    refresh();
}

void CalculatorWindow::tick() {
    update_inactive_pause();
    if (autosave_job_ &&
        autosave_job_->wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        try {
            autosave_job_->get();
        } catch (const std::exception& error) {
            note(ui("Autosave failed: %1").arg(localized_error(error.what())), LogLevel::warning);
        }
        autosave_job_.reset();
    }
    if (storage_dialog_active_)
        return;
    if (import_future_) {
        finish_import();
        return;
    }
    const auto observed = observation();
    if (script_running()) {
        poll_script();
        refresh();
        return;
    }
    if (!observed.fault.empty() && observed.fault != reported_fault_) {
        reported_fault_ = observed.fault;
        report_error(localized_error(reported_fault_.c_str()));
    }
    if (shown_running_ && !observed.running && !script_running()) {
        release_inputs();
        update_actions();
    }
    if (shown_running_ != observed.running)
        note(observed.running ? ui("Execution resumed.") : ui("Execution paused."),
             LogLevel::debug);
    if (observed.running || shown_running_ != observed.running ||
        shown_breakpoint_ != observed.breakpoint)
        refresh_observation(observed, false);
}

void CalculatorWindow::refresh() {
    if (storage_dialog_active_ || import_future_)
        return;
    refresh_observation(observation(), true);
}

void CalculatorWindow::refresh_observation(const RuntimeObservation& observed, bool force) {
    if (!observed.loaded) {
        statusBar()->showMessage(ui("No ROM"));
        return;
    }
    if (shown_exam_ != observed.examination_mode || shown_sd_busy_ != observed.sd_busy) {
        if (shown_exam_ != observed.examination_mode) {
            shown_exam_ = observed.examination_mode;
            storage_panel_->invalidate();
        }
        update_actions();
    }
    if (!shown_breakpoint_ && observed.breakpoint && !observed.watchpoint_hit) {
        note(ui("Breakpoint %1").arg(hex32(observed.cpu.pc)));
        if (show_breakpoint_) {
            disassembly_dock_->show();
            disassembly_dock_->raise();
        }
    }
    const bool state_changed =
        shown_running_ != observed.running || shown_breakpoint_ != observed.breakpoint;
    shown_running_ = observed.running;
    shown_breakpoint_ = observed.breakpoint;
    if (force || state_changed) {
        run_action_->setText(observed.running ? ui("Pause") : ui("Run"));
        run_action_->setIcon(
            style()->standardIcon(observed.running ? QStyle::SP_MediaPause : QStyle::SP_MediaPlay));
    }
    screen_->present(observed);
    refresh_backlight(observed);
    if (auto* face = dynamic_cast<Faceplate*>(
            calculator_->findChild<QWidget*>(QStringLiteral("calculator-body"))))
        face->set_exam_led(observed.exam_led_level);
    if (dock_screen_ && split_display_)
        dock_screen_->present(observed);
    // Keep LCD/input updates at 60 Hz, but do not recreate toolbar icons,
    // reformat status labels, or inspect debug state at the display frame rate.
    if (force || state_changed || !observed.running || !inspector_clock_.isValid() ||
        inspector_clock_.elapsed() >= debug_refresh_ms_) {
        inspector_clock_.start();
        const QString run_state = observed.breakpoint ? ui("Breakpoint")
                                  : observed.running  ? ui("Running")
                                                      : ui("Paused");
        if (!storage_notice_.isActive())
            statusBar()->showMessage(run_state);
        pc_status_->setText(QStringLiteral("PC %1").arg(hex32(observed.cpu.pc)));
        display_status_->setText(observed.lcd_enabled && !observed.deep_standby ? ui("LCD on")
                                                                                : ui("LCD off"));
        keyboard_status_->setText(keyboard_layout_title(keyboard_layout_));
        sd_status_->setText(observed.sd_present
                                ? QStringLiteral("SD %1%2").arg(
                                      display_size(observed.sd_capacity, storage_size_style_),
                                      observed.sd_modified ? QStringLiteral("*") : QString{})
                                : ui("No SD card"));
        debug_status_->setText(ui("Breakpoints: %1")
                                   .arg(qulonglong(observed.breakpoints.size() +
                                                   observed.conditional_breakpoints.size())));
        target_status_->setText(ui("Target %1").arg(speed_->currentText()));
        if (observed.profile.battery_adc) {
            const auto adc = ui("ADC channel %1").arg(observed.profile.battery_channel) +
                             QStringLiteral("  %1").arg(observed.battery_input);
            battery_status_->setText(observed.battery_percent
                                         ? ui("Battery %1%").arg(*observed.battery_percent)
                                         : QStringLiteral("ADC %1").arg(observed.battery_input));
            battery_status_->setToolTip(adc);
        } else {
            battery_status_->clear();
            battery_status_->setToolTip({});
        }
        speed_status_->setText(QStringLiteral("x%1").arg(observed.model_rate, 0, 'f',
                                                         observed.model_rate < 0.5 ? 2 : 1));
        update_serial_status();
        if (registers_dock_->isVisible())
            update_registers();
        if (disassembly_dock_->isVisible())
            update_disassembly();
        update_watchpoints(observed);
        update_breakpoints();
    }
    if (debug_workspace_ && state_changed && !observed.running)
        debug_workspace_->refresh_on_stop();
}

void CalculatorWindow::update_registers() {
    if (!observation().loaded) {
        registers_->clear();
        return;
    }
    const auto cpu = observation().cpu;
    QString text;
    for (unsigned i = 0; i < 8; ++i)
        text += QStringLiteral("R%1  %2    R%3  %4\n")
                    .arg(i, 2, 10, QLatin1Char('0'))
                    .arg(hex32(cpu.r[i]))
                    .arg(i + 8, 2, 10, QLatin1Char('0'))
                    .arg(hex32(cpu.r[i + 8]));
    text += QStringLiteral("\nPC   %1    PR   %2\nSR   %3    GBR  %4\nVBR  %5\n")
                .arg(hex32(cpu.pc), hex32(cpu.pr), hex32(cpu.sr), hex32(cpu.gbr), hex32(cpu.vbr));
    text += QStringLiteral("MACH %1    MACL %2\nSSR  %3    SPC  %4\n")
                .arg(hex32(cpu.mach), hex32(cpu.macl), hex32(cpu.ssr), hex32(cpu.spc));
    text += ui("\nIRQ %1    EXC %2    ILL %3\n")
                .arg(qulonglong(cpu.interrupts))
                .arg(qulonglong(cpu.exceptions))
                .arg(qulonglong(cpu.illegal));
    update_text(registers_, text);
}

void CalculatorWindow::update_watchpoints(const RuntimeObservation& observed) {
    if (observed.watchpoints != displayed_watchpoints_) {
        const auto index = watch_list_->currentIndex();
        displayed_watchpoints_ = observed.watchpoints;
        watch_list_->clear();
        for (const auto& point : displayed_watchpoints_) {
            const auto mode = point.access == WatchAccess::read    ? QStringLiteral("R")
                              : point.access == WatchAccess::write ? QStringLiteral("W")
                                                                   : QStringLiteral("RW");
            watch_list_->addItem(
                QStringLiteral("%1 - %2  %3")
                    .arg(hex32(point.address), hex32(point.address + point.size - 1), mode));
        }
        if (index >= 0 && index < watch_list_->count())
            watch_list_->setCurrentIndex(index);
    }
    if (observed.watchpoint_hit && observed.watchpoint_hit != displayed_watch_hit_) {
        const auto& hit = *observed.watchpoint_hit;
        note(ui("Data breakpoint: %1 at %2, PC %3, value %4 (%5 bytes)")
                 .arg(hit.access == WatchAccess::read ? ui("Read") : ui("Write"),
                      hex32(hit.address), hex32(hit.pc), hex32(hit.value))
                 .arg(hit.width));
    }
    displayed_watch_hit_ = observed.watchpoint_hit;
}

void CalculatorWindow::update_breakpoints() {
    auto observed = observation();
    if (observed.breakpoints == displayed_breakpoints_ &&
        observed.conditional_breakpoints == displayed_conditional_breakpoints_)
        return;
    displayed_breakpoints_ = std::move(observed.breakpoints);
    displayed_conditional_breakpoints_ = std::move(observed.conditional_breakpoints);
    const auto previous = breakpoint_list_->currentData();
    const bool conditional = breakpoint_list_->currentData(Qt::UserRole + 1).toBool();
    breakpoint_list_->clear();
    for (auto address : displayed_breakpoints_)
        breakpoint_list_->addItem(hex32(address), address);
    for (const auto& point : displayed_conditional_breakpoints_) {
        breakpoint_list_->addItem(hex32(point.address) + QStringLiteral("  [") +
                                      QString::fromStdString(describe_breakpoint_condition(point)) +
                                      QLatin1Char(']'),
                                  point.address);
        breakpoint_list_->setItemData(breakpoint_list_->count() - 1, true, Qt::UserRole + 1);
    }
    for (int i = 0; i < breakpoint_list_->count(); ++i) {
        if (breakpoint_list_->itemData(i) == previous &&
            breakpoint_list_->itemData(i, Qt::UserRole + 1).toBool() == conditional) {
            breakpoint_list_->setCurrentIndex(i);
            break;
        }
    }
}

void CalculatorWindow::update_disassembly() {
    // Visibility and focus changes can arrive even for a disabled dock. Never
    // queue a synchronous read behind a long native storage transaction.
    if (storage_dialog_active_ || import_future_)
        return;
    const auto observed = observation();
    if (!observed.loaded) {
        disassembly_->clear();
        return;
    }
    try {
        const bool follow = follow_pc_->isChecked();
        const auto selected = follow ? 0u : parse_address(disassembly_address_->text());
        const auto [address, rows] = runtime_.call([follow, selected](Session& session) {
            const auto pc = follow ? session.machine().cpu.pc : selected;
            return std::pair{pc, inspect_disassembly(session.machine(), pc, 24)};
        });
        // Continue refreshing instructions while the user prepares a manual jump.
        if (follow && !disassembly_address_->isModified() &&
            !disassembly_address_->hasSelectedText())
            disassembly_address_->setText(hex32(address));
        QString text;
        for (const auto& row : rows) {
            const auto condition = std::ranges::find(observed.conditional_breakpoints, row.address,
                                                     &ConditionalBreakpoint::address);
            const bool conditional = condition != observed.conditional_breakpoints.end();
            const bool ordinary = std::ranges::binary_search(observed.breakpoints, row.address);
            const char marker = conditional ? (ordinary ? '+' : '?') : (ordinary ? '*' : ' ');
            const auto markers = QStringLiteral("%1%2 ")
                                     .arg(row.pc ? QLatin1Char('>') : QLatin1Char(' '))
                                     .arg(QLatin1Char(marker));
            text += markers + hex32(row.address) + QStringLiteral("  ") +
                    QStringLiteral("%1  ")
                        .arg(unsigned(row.opcode), 4, 16, QLatin1Char('0'))
                        .toUpper() +
                    QString::fromStdString(row.text);
            if (conditional)
                text +=
                    "  [" + QString::fromStdString(describe_breakpoint_condition(*condition)) + "]";
            text += QLatin1Char('\n');
        }
        update_text(disassembly_, text);
    } catch (const std::exception& e) {
        update_text(disassembly_, ui("Unavailable: %1").arg(localized_error(e.what())));
    }
}

void CalculatorWindow::inspect_memory() {
    if (storage_dialog_active_ || import_future_)
        return;
    try {
        const auto address = parse_address(memory_address_->text());
        const auto count = std::size_t(memory_count_->value());
        const auto [bytes, cycles] = runtime_.call([address, count](Session& session) {
            return std::pair{session.read_array(address, count), session.machine().cpu.cycles};
        });
        QString text;
        memory_->setToolTip(ui("Cycle %1").arg(qulonglong(cycles)));
        for (std::size_t i = 0; i < bytes.size(); i += 16) {
            text += hex32(address + u32(i)) + QStringLiteral("  ");
            QString ascii;
            for (std::size_t j = 0; j < 16; ++j) {
                if (i + j < bytes.size()) {
                    const u8 value = bytes[i + j];
                    text += hex8(value) + QLatin1Char(' ');
                    ascii +=
                        value >= 32 && value <= 126 ? QLatin1Char(char(value)) : QLatin1Char('.');
                } else {
                    text += QStringLiteral("   ");
                }
            }
            text += QStringLiteral(" ") + ascii + QLatin1Char('\n');
        }
        memory_->setPlainText(text);
    } catch (const std::exception& e) {
        memory_->setPlainText(ui("Inspection refused: %1").arg(localized_error(e.what())));
    }
}

void CalculatorWindow::configure_breakpoint() {
    if (serial_connected() || storage_dialog_active_ || import_future_)
        return;
    try {
        const auto address = parse_address(breakpoint_address_->text());
        if ((address & 1u) != 0)
            throw Fault(
                ui("SuperH instruction breakpoints must be halfword-aligned").toStdString());
        auto expression = breakpoint_condition_->text().trimmed().toStdString();
        runtime_.call([address, expression = std::move(expression)](Session& session) {
            if (expression.empty())
                session.machine().add_breakpoint(address);
            else
                session.machine().add_conditional_breakpoint(address, expression);
        });
        if (observation().breakpoint)
            set_running(false);
        refresh();
        note(ui("Set breakpoint at %1.").arg(hex32(address)));
    } catch (const std::exception& e) {
        note(localized_error(e.what()));
        statusBar()->showMessage(localized_error(e.what()));
    }
}

void CalculatorWindow::step_once() {
    if (serial_connected() || storage_dialog_active_ || import_future_)
        return;
    set_running(false);
    try {
        runtime_.call([](Session& session) { session.step_cycle(); });
        refresh();
    } catch (const std::exception& e) {
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::debug_run_to(u32 target) {
    if (serial_connected() || storage_dialog_active_ || import_future_ || !observation().loaded)
        return;
    try {
        release_inputs();
        runtime_.run_to(target, speed_->currentData().toUInt());
        reported_fault_.clear();
        refresh();
    } catch (const std::exception& e) {
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::debug_step_over() {
    if (serial_connected() || storage_dialog_active_ || import_future_ || !observation().loaded)
        return;
    set_running(false);
    try {
        const auto next = runtime_.call([](Session& session) -> std::optional<u32> {
            const auto& m = session.machine();
            const auto op = m.peek(m.cpu.pc, 2);
            // BSR, BSRF Rn and JSR @Rn all return to PC+4 after their delay slot.
            if ((op & 0xf000u) == 0xb000u || (op & 0xf0ffu) == 0x0003u || (op & 0xf0ffu) == 0x400bu)
                return m.cpu.pc + 4u;
            return std::nullopt;
        });
        if (next)
            debug_run_to(*next);
        else
            step_once();
    } catch (const std::exception& e) {
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::debug_step_out() {
    if (serial_connected() || storage_dialog_active_ || import_future_ || !observation().loaded)
        return;
    set_running(false);
    // SuperH has no hardware call stack; PR is the current return address.
    debug_run_to(observation().cpu.pr);
}

void CalculatorWindow::debug_edit_register() {
    if (serial_connected() || storage_dialog_active_ || import_future_ || !observation().loaded)
        return;
    set_running(false);
    const auto cpu = observation().cpu;
    QStringList names;
    for (int i = 0; i < 16; ++i)
        names << QStringLiteral("R%1").arg(i);
    const std::array special{std::pair{"PC", &CpuState::pc},    std::pair{"PR", &CpuState::pr},
                             std::pair{"SR", &CpuState::sr},    std::pair{"GBR", &CpuState::gbr},
                             std::pair{"VBR", &CpuState::vbr},  std::pair{"MACH", &CpuState::mach},
                             std::pair{"MACL", &CpuState::macl}};
    for (const auto& [name, member] : special) {
        (void)member;
        names << QString::fromLatin1(name);
    }
    bool ok = false;
    const auto reg =
        QInputDialog::getItem(this, ui("Edit register…"), ui("Register"), names, 0, false, &ok);
    if (!ok)
        return;
    const auto index = names.indexOf(reg);
    if (index < 0)
        return;
    const auto current =
        index < 16 ? cpu.r[std::size_t(index)] : cpu.*special[std::size_t(index - 16)].second;
    const auto value = input_name(
        this, ui("Edit register…"), reg, hex32(current), &ok,
        [&](const QString& text) {
            try {
                if ((parse_address(text) & 1u) && reg == QStringLiteral("PC"))
                    return ui("Enter an even address for the program counter.");
            } catch (const std::exception& e) {
                return localized_error(e.what());
            }
            return QString{};
        },
        {}, InputKind::literal);
    if (!ok)
        return;
    try {
        const auto number = parse_address(value);
        if (reg == QStringLiteral("PC") && (number & 1u))
            throw Fault("SuperH instruction breakpoints must be halfword-aligned");
        runtime_.call([index, special, number](Session& session) {
            auto& m = session.machine();
            m.clear_call_stack();
            if (index < 16) {
                if (std::ranges::any_of(m.debug_freezes(), [index](const auto& point) {
                        return !point.memory_width && point.register_index == unsigned(index);
                    }))
                    m.debug_set_freeze("R" + std::to_string(index), number);
                else
                    m.cpu.r[std::size_t(index)] = number;
            } else if (special[std::size_t(index - 16)].second == &CpuState::sr)
                m.set_sr(number);
            else
                m.cpu.*special[std::size_t(index - 16)].second = number;
        });
        refresh();
    } catch (const std::exception& e) {
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::press(const std::string& key) {
    if (script_locked() || !observation().loaded || import_future_ || storage_dialog_active_)
        return;
    if ((key == "LIGHT" || key == "HELP") && observation().profile.id != fx_sh3_slim_boot.id)
        return;
    try {
        ++manual_held_[key];
        auto& count = held_[key];
        if (count == 0) {
            runtime_.call([key](Session& session) { session.machine().key(key, "down"); });
            ++count;
            record_key(key, true);
            if (key == "SHIFT") {
                shift_pending_ = !shift_pending_;
            } else {
                const auto light_key =
                    rom_identity_.board == BoardVariant::fd10_pro ? "ALPHA" : "OPTN";
                if (observation().profile.id != fx_sh3_slim_boot.id && key == light_key &&
                    (shift_pending_ || held_.contains("SHIFT")))
                    toggle_backlight();
                shift_pending_ = false;
            }
        } else
            ++count;
    } catch (const std::exception& e) {
        held_.erase(key);
        release_inputs();
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::release(const std::string& key) {
    auto found = held_.find(key);
    auto manual = manual_held_.find(key);
    if (script_locked() || !observation().loaded || import_future_ || storage_dialog_active_ ||
        found == held_.end() || manual == manual_held_.end())
        return;
    if (!--manual->second)
        manual_held_.erase(manual);
    try {
        if (--found->second == 0) {
            held_.erase(found);
            runtime_.call([key](Session& session) { session.machine().key(key, "up"); });
            record_key(key, false);
        }
    } catch (const std::exception& e) {
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::release_manual_inputs() {
    if (!script_running()) {
        release_inputs();
        return;
    }
    keyboard_down_.clear();
    const auto contacts = manual_held_;
    for (const auto& [key, count] : contacts)
        for (unsigned i = 0; i < count; ++i)
            release(key);
}

void CalculatorWindow::release_inputs() {
    stop_script();
    for (const auto& entry : held_)
        record_key(entry.first, false);
    keyboard_down_.clear();
    shift_pending_ = false;
    if (observation().loaded && !held_.empty() && !storage_dialog_active_ && !import_future_)
        runtime_.call([](Session& session) { session.machine().key("", "release-all"); });
    held_.clear();
    manual_held_.clear();
}

namespace {
bool editing_input(const QWidget* window) {
    for (auto* w = QApplication::focusWidget(); w && w != window; w = w->parentWidget()) {
        if (qobject_cast<QLineEdit*>(w) || qobject_cast<QAbstractSpinBox*>(w) ||
            qobject_cast<QComboBox*>(w) || qobject_cast<QKeySequenceEdit*>(w) ||
            qobject_cast<QPlainTextEdit*>(w) || qobject_cast<QTextEdit*>(w))
            return true;
    }
    return false;
}
template <class Edit> bool down_to_end(Edit* edit, Qt::KeyboardModifiers mods) {
    if (!edit || edit->isReadOnly() || dynamic_cast<CodeEditor*>(edit))
        return false;
    auto cursor = edit->textCursor();
    if (!cursor.atEnd() && !cursor.movePosition(QTextCursor::Down)) {
        cursor = edit->textCursor();
        cursor.movePosition(QTextCursor::End, mods.testFlag(Qt::ShiftModifier)
                                                  ? QTextCursor::KeepAnchor
                                                  : QTextCursor::MoveAnchor);
        edit->setTextCursor(cursor);
        return true;
    }
    return false;
}
} // namespace

void CalculatorWindow::keyPressEvent(QKeyEvent* event) {
    if (editing_input(this) ||
        event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
        QMainWindow::keyPressEvent(event);
        return;
    }
    const auto key = host_key(bindings_, *event);
    if (!import_future_ && !storage_dialog_active_ && observation().loaded && !key.empty()) {
        if (!script_locked() && !event->isAutoRepeat() && !keyboard_down_.contains(event->key())) {
            keyboard_down_.emplace(event->key(), key);
            press(key);
        }
        event->accept();
        return;
    }
    QMainWindow::keyPressEvent(event);
}

void CalculatorWindow::keyReleaseEvent(QKeyEvent* event) {
    const auto found = keyboard_down_.find(event->key());
    if (found != keyboard_down_.end()) {
        if (!event->isAutoRepeat()) {
            auto key = found->second;
            keyboard_down_.erase(found);
            release(key);
        }
        event->accept();
        return;
    }
    QMainWindow::keyReleaseEvent(event);
}

#ifdef Q_OS_WIN
void CalculatorWindow::refresh_fullscreen_taskbar() {
    const auto margins = fullscreen_taskbar_margins(*this);
    if (contentsMargins() != margins) {
        setContentsMargins(margins);
        layout()->activate();
    }
    if (!isFullScreen())
        fullscreen_guard_.stop();
}
#endif

void CalculatorWindow::queue_fullscreen_sync() {
#ifdef Q_OS_WIN
    if (fullscreen_sync_pending_ || QGuiApplication::platformName() != QStringLiteral("windows"))
        return;
    fullscreen_sync_pending_ = true;
    QTimer::singleShot(0, this, [this] {
        fullscreen_sync_pending_ = false;
        if (!isVisible() || !windowHandle())
            return;
        const bool fullscreen = isFullScreen();
        if (fullscreen && !fullscreen_guard_.isActive())
            fullscreen_guard_.start();
        refresh_fullscreen_taskbar();
        if (!fullscreen && !fullscreen_shell_marked_)
            return;
        // On Windows Qt fullscreen is an undecorated native window. The Shell's
        // automatic fullscreen detection can lag after dock/layout changes.
        // Mark it explicitly, without toggling visibility, topmost or window state.
        const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(init) && init != RPC_E_CHANGED_MODE)
            return;
        ITaskbarList2* taskbar = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_TaskbarList, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_ITaskbarList2, reinterpret_cast<void**>(&taskbar)))) {
            if (SUCCEEDED(taskbar->HrInit()) &&
                SUCCEEDED(taskbar->MarkFullscreenWindow(reinterpret_cast<HWND>(winId()),
                                                        fullscreen ? TRUE : FALSE)))
                fullscreen_shell_marked_ = fullscreen;
            taskbar->Release();
        }
        if (SUCCEEDED(init))
            CoUninitialize();
    });
#endif
}

bool CalculatorWindow::event(QEvent* event) {
    if (event->type() == QEvent::WindowStateChange || event->type() == QEvent::WindowActivate)
        queue_fullscreen_sync();
    if (event->type() == QEvent::WindowDeactivate && !script_locked())
        release_manual_inputs();
    const auto handled = QMainWindow::event(event);
#ifdef Q_OS_WIN
    // Qt can recreate the HWND and replace its icons during a DPI change.
    if (event->type() == QEvent::WinIdChange || event->type() == QEvent::Show
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
        || event->type() == QEvent::DevicePixelRatioChange
#endif
    )
        configure_desktop_window(*this);
#endif
    if (event->type() == QEvent::LanguageChange && model_status_)
        retranslate();
    return handled;
}

bool CalculatorWindow::eventFilter(QObject* watched, QEvent* event) {
    const auto type = event->type();
    if (type == QEvent::KeyPress && watched == QApplication::focusWidget()) {
        const auto* key = static_cast<QKeyEvent*>(event);
        const auto mods = key->modifiers();
        if (key->key() == Qt::Key_Down && !(mods & ~Qt::ShiftModifier) &&
            (down_to_end(qobject_cast<QPlainTextEdit*>(watched), mods) ||
             down_to_end(qobject_cast<QTextEdit*>(watched), mods))) {
            event->accept();
            return true;
        }
    }
    if (watched == disassembly_address_ && type == QEvent::KeyPress &&
        static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape && follow_pc_->isChecked() &&
        (disassembly_address_->isModified() || disassembly_address_->hasSelectedText())) {
        disassembly_address_->setModified(false);
        disassembly_address_->deselect();
        update_disassembly();
        event->accept();
        return true;
    }
    if (type == QEvent::ToolTip) {
        if (auto* menu = qobject_cast<QMenu*>(watched); menu && state_fork_action_ &&
                                                        !state_fork_action_->isEnabled() &&
                                                        observation().loaded) {
            const auto* help = static_cast<QHelpEvent*>(event);
            if (menu->actionAt(help->pos()) == state_fork_action_) {
                QToolTip::showText(help->globalPos(), state_fork_action_->toolTip(), menu,
                                   menu->actionGeometry(state_fork_action_));
                return true;
            }
        }
        auto* dock = qobject_cast<QDockWidget*>(watched);
        if (dock && dock->parentWidget() == this && !dock->isFloating() && dock->widget()) {
            const auto* help = static_cast<QHelpEvent*>(event);
            auto title = dock->rect();
            const auto body = dock->widget()->geometry();
            if (dock->features().testFlag(QDockWidget::DockWidgetVerticalTitleBar))
                title.setRight(body.left() - 1);
            else
                title.setBottom(body.top() - 1);
            if (title.contains(help->pos())) {
                QToolTip::showText(help->globalPos(), ui(dock_description(dock->objectName())),
                                   dock, title);
                return true;
            }
        }
    }
    if (storage_panel_ && (type == QEvent::DragEnter || type == QEvent::DragMove ||
                           type == QEvent::Drop || type == QEvent::DragLeave)) {
        // QWindow gets the native drag before Qt forwards it to a child.
        // The forwarded event may no longer have the spontaneous flag.
        if (auto* native = qobject_cast<QWindow*>(watched);
            native && (native == windowHandle() ||
                       (storage_dock_ && native == storage_dock_->windowHandle()))) {
            if (type == QEvent::DragLeave || type == QEvent::Drop)
                storage_panel_->end_file_drag();
            else if (!QApplication::activeModalWidget())
                storage_panel_->track_file_drag(*static_cast<QDropEvent*>(event));
        }
        auto* widget = qobject_cast<QWidget*>(watched);
        // Ignore other top-level windows and all dialog controls. A floating
        // dock belongs to this workbench even though it has a native window.
        auto* top = widget ? widget->window() : nullptr;
        const bool owned = top == this || (qobject_cast<QDockWidget*>(top) && isAncestorOf(top));
        if (owned && !QApplication::activeModalWidget() && !QApplication::activePopupWidget()) {
            if (type == QEvent::DragLeave) {
                storage_panel_->end_file_drag();
            } else {
                auto* drop = static_cast<QDropEvent*>(event);
                if (type == QEvent::Drop)
                    storage_panel_->end_file_drag();
                if (drop->mimeData()->hasUrls()) {
                    if (type != QEvent::Drop)
                        storage_panel_->track_file_drag(*drop);
                    const auto global = widget->mapToGlobal(drop->position().toPoint());
                    if (widget == storage_panel_ || storage_panel_->isAncestorOf(widget))
                        storage_panel_->handle_file_drop(*drop, global, type == QEvent::Drop);
                    else
                        dispatch_file_drop(*drop, global, type == QEvent::Drop);
                    return true;
                }
            }
        }
    }
    // Floating and redocking can temporarily hide a dock. Only a genuine close
    // should rejoin the calculator, not visibilityChanged during a layout change.
    if (event->type() == QEvent::Close && split_display_ && !changing_split_ && !closing_ &&
        isVisible() && (watched == lcd_dock_ || watched == keypad_dock_)) {
        if (!storage_dialog_active_ && !import_future_)
            set_split_display(false);
        event->ignore();
        return true;
    }
    if (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress &&
        event->type() != QEvent::KeyRelease)
        return QMainWindow::eventFilter(watched, event);
    const auto* widget = qobject_cast<QWidget*>(watched);
    if (!widget || !calculator_ || QApplication::activeModalWidget() ||
        QApplication::activePopupWidget() || storage_dialog_active_ || import_future_ ||
        !observation().loaded)
        return QMainWindow::eventFilter(watched, event);
    const bool calculator_target =
        widget == this || widget == calculator_split_ || widget == calculator_scroll_ ||
        calculator_scroll_->isAncestorOf(widget) ||
        (lcd_dock_ && (widget == lcd_dock_ || lcd_dock_->isAncestorOf(widget))) ||
        (keypad_dock_ && (widget == keypad_dock_ || keypad_dock_->isAncestorOf(widget)));
    auto* key = static_cast<QKeyEvent*>(event);
    if (event->type() == QEvent::KeyRelease && keyboard_down_.contains(key->key()) &&
        (widget == this || isAncestorOf(widget))) {
        keyReleaseEvent(key);
        return true;
    }
    if (!calculator_target || editing_input(this) ||
        (host_key(bindings_, *key).empty() && !keyboard_down_.contains(key->key())))
        return QMainWindow::eventFilter(watched, event);
    if (event->type() == QEvent::KeyPress)
        keyPressEvent(key);
    else if (event->type() == QEvent::KeyRelease)
        keyReleaseEvent(key);
    event->accept();
    return true;
}

void CalculatorWindow::note(const QString& message, LogLevel level) {
    static constexpr std::array names{"DEBUG", "INFO", "WARN", "ERROR"};
    const auto line =
        QStringLiteral("[%1] %2 %3")
            .arg(QString::fromLatin1(names[std::size_t(level)]),
                 QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")), message);
    if (log_records_.size() >= 2000) {
        log_records_.erase(log_records_.begin(), log_records_.begin() + 200);
        log_records_.emplace_back(level, line);
        rebuild_log();
    } else {
        log_records_.emplace_back(level, line);
        if (level >= log_level_)
            log_->appendPlainText(line);
    }
}
void CalculatorWindow::rebuild_log() {
    log_->clear();
    for (const auto& [level, line] : log_records_)
        if (level >= log_level_)
            log_->appendPlainText(line);
}

void CalculatorWindow::report_error(const QString& message) {
    set_running(false);
    note(ui("Stopped: %1").arg(message), LogLevel::error);
    statusBar()->showMessage(message);
}

const QImage& CalculatorWindow::rendered() const {
    return screen_->image();
}

void CalculatorWindow::retranslate() {
    retranslate_children(this);
    screen_->setAccessibleName(ui("Calculator LCD"));
    if (watch_mode_) {
        watch_mode_->setItemText(0, ui("Read"));
        watch_mode_->setItemText(1, ui("Write"));
        watch_mode_->setItemText(2, ui("Read / write"));
    }
    for (const auto& language : ui_languages) {
        const auto code = QString::fromLatin1(language.code);
        if (auto* item = findChild<QAction*>(QStringLiteral("language-") + code))
            item->setChecked(code == active_language());
    }
    if (debug_workspace_)
        debug_workspace_->retranslate();
    if (storage_panel_)
        storage_panel_->retranslate();
    if (!storage_dialog_active_ && !import_future_) {
        update_actions();
        refresh();
    }
}

static QString recent_label(const QString& path) {
    return QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
}

void CalculatorWindow::refresh_recent_list() {
    if (!recent_list_)
        return;
    recent_list_->clear();
    if (!test_mode_) {
        const auto recent = AppSettings().value(QStringLiteral("recentBackups")).toStringList();
        for (const auto& path : recent) {
            auto* item = new QListWidgetItem(style()->standardIcon(QStyle::SP_FileIcon),
                                             recent_label(path), recent_list_);
            item->setData(Qt::UserRole, path);
            item->setToolTip(path);
            if (!QFileInfo(path).isFile())
                item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
        }
    }
    recent_list_->setVisible(recent_list_->count() > 0);
    welcome_empty_->setVisible(recent_list_->count() == 0);
}

void CalculatorWindow::update_identity() {
    rom_identity_ = {};
    if (observation().loaded)
        rom_identity_ = runtime_.call([](Session& session) { return session.baseline_identity(); });
    if (backlight_action_)
        hint(backlight_action_, observation().profile.id == fx_sh3_slim_boot.id
                                    ? "Toggle backlight (LIGHT)"
                                : rom_identity_.board == BoardVariant::fd10_pro
                                    ? "Toggle backlight (SHIFT, then ALPHA)"
                                    : "Toggle backlight (SHIFT, then OPTN)");
}

void CalculatorWindow::preferences(const QString& editor_language) {
    release_inputs();
    auto draft = editor_selections();
    QDialog dialog(QApplication::activeModalWidget() ? QApplication::activeModalWidget() : this);
    dialog.setObjectName(QStringLiteral("preferences-dialog"));
    dialog.setWindowTitle(ui("Preferences…"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* content = new QHBoxLayout;
    auto* nav = new QListWidget(&dialog);
    nav->setObjectName(QStringLiteral("preferences-navigation"));
    nav->setSpacing(4);
    nav->setIconSize(QSize(20, 20));
    nav->setUniformItemSizes(true);
    nav->setFrameShape(QFrame::NoFrame);
    nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* stack = new QStackedWidget(&dialog);
    content->addWidget(nav);
    content->addWidget(stack, 1);
    layout->addLayout(content, 1);
    const auto page = [&](const QString& title, const QIcon& icon) {
        auto* item = new QListWidgetItem(icon, title, nav);
        item->setSizeHint(QSize(nav->fontMetrics().horizontalAdvance(title) + 44,
                                std::max(36, nav->fontMetrics().height() + 12)));
        auto* scroll = new QScrollArea(stack);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        auto* widget = new QWidget;
        auto* outer = new QVBoxLayout(widget);
        outer->setContentsMargins(6, 4, 6, 6);
        outer->setSpacing(8);
        outer->setAlignment(Qt::AlignTop);
        scroll->setWidget(widget);
        stack->addWidget(scroll);
        return outer;
    };
    QList<QFormLayout*> forms;
    const auto section = [&](QVBoxLayout* parent, const QString& name) {
        auto* box = new QGroupBox(name, parent->parentWidget());
        box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        auto* inner = new QFormLayout(box);
        forms.append(inner);
        inner->setContentsMargins(10, 5, 10, 7);
        inner->setVerticalSpacing(5);
        inner->setHorizontalSpacing(12);
        inner->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        inner->setRowWrapPolicy(QFormLayout::WrapLongRows);
        inner->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        parent->addWidget(box);
        return inner;
    };
    const int field_width =
        std::clamp(38 * dialog.fontMetrics().horizontalAdvance(QLatin1Char('0')), 300, 440);
    const int second_label =
        std::max(dialog.fontMetrics().horizontalAdvance(ui("Snapshots per ROM")),
                 dialog.fontMetrics().horizontalAdvance(ui("GIF scale")));
    const auto paired = [second_label](QWidget* first, const QString& title, QWidget* second) {
        auto* row = new QHBoxLayout;
        row->setSpacing(12);
        row->addWidget(first);
        row->addSpacing(8);
        auto* label = new QLabel(title);
        label->setMinimumWidth(second_label);
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        label->setBuddy(second);
        row->addWidget(label);
        row->addWidget(second);
        row->addStretch();
        return row;
    };
    AppSettings settings;
    auto* general = page(ui("General"), style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    auto* emulation = page(ui("Emulation"), menu_art(palette(), MenuArt::device));
    auto* workspace = page(ui("View"), menu_art(palette(), MenuArt::display));
    auto* editor_form = page(ui("Editor"), editor_icon(palette(), ToolIcon::program));
    auto* startup = section(general, ui("General settings"));
    auto* language = new QComboBox(&dialog);
    for (const auto& entry : ui_languages)
        language->addItem(QString::fromUtf8(entry.name), QString::fromLatin1(entry.code));
    language->setCurrentIndex(language->findData(active_language()));
    auto* reopen = new QCheckBox(ui("Reopen last ROM on startup"), &dialog);
    reopen->setChecked(settings.value(QStringLiteral("startup/reopen"), true).toBool());
    startup->addRow(ui("Language"), language);
    startup->addRow(reopen);

    auto* saving = section(general, ui("Autosave"));
    auto* autosave_enabled = new QCheckBox(ui("Automatically save snapshots"), &dialog);
    autosave_enabled->setObjectName("preferences-autosave");
    autosave_enabled->setChecked(autosave_timer_.isActive());
    saving->addRow(autosave_enabled);
    auto* minutes = new QSpinBox(&dialog);
    minutes->setObjectName("preferences-autosave-minutes");
    minutes->setRange(1, 1440);
    minutes->setSuffix(ui(" min"));
    minutes->setValue(settings.value("autosave/minutes", 5).toInt());
    auto* keep = new QSpinBox(&dialog);
    keep->setObjectName("preferences-autosave-keep");
    keep->setRange(1, 999);
    keep->setValue(autosave_keep_);
    for (auto* option : {minutes, keep}) {
        option->setEnabled(autosave_enabled->isChecked());
        connect(autosave_enabled, &QCheckBox::toggled, option, &QSpinBox::setEnabled);
    }
    saving->addRow(ui("Save interval"), paired(minutes, ui("Snapshots per ROM"), keep));

    auto* arrangement = section(workspace, ui("Main window"));
    auto* theme = new QComboBox(&dialog);
    theme->setObjectName("preferences-theme");
    theme->addItem(ui("System"), QString{});
    for (const auto& name : QStyleFactory::keys())
        theme->addItem(name, name);
    theme->setCurrentIndex(std::max(0, theme->findData(settings.value("ui/theme").toString())));
    arrangement->addRow(ui("Theme"), theme);
    auto* layout_choice = new QComboBox(&dialog);
    layout_choice->setObjectName("preferences-layout");
    auto* manage_layout =
        manager_button(&dialog, "preferences-manage-layouts", ui("Manage layouts…"));
    const auto fill_layouts = [&](const QString& selected) {
        layout_choice->clear();
        layout_choice->addItem(ui("Current layout"));
        rebuild_layout_menu();
        for (auto* item : layout_menu_->actions()) {
            if (item->data().isValid())
                layout_choice->addItem(item->text().replace("&&", "&"), item->data());
        }
        layout_choice->setCurrentIndex(std::max(0, layout_choice->findData(selected)));
    };
    fill_layouts({});
    connect(manage_layout, &QPushButton::clicked, &dialog, [&] {
        auto selected = layout_choice->currentData().toString();
        manage_layouts(&selected);
        fill_layouts(selected);
    });
    arrangement->addRow(ui("Layout"), managed_choice(layout_choice, manage_layout));
    auto* appearance_fields = section(workspace, ui("Calculator"));
    auto* separate = new QCheckBox(ui("Separate LCD and keypad"), &dialog);
    separate->setObjectName("preferences-split");
    const bool split_display_before = split_display_;
    separate->setChecked(split_display_);
    appearance_fields->addRow(separate);
    const std::array titles{ui("Rotation"), ui("LCD rotation"), ui("Keypad rotation")};
    std::array<QComboBox*, 3> angles{};
    for (std::size_t i = 0; i < angles.size(); ++i) {
        auto* angle = new QComboBox(&dialog);
        angles[i] = angle;
        angle->setObjectName(QStringLiteral("preferences-rotation-%1").arg(i));
        for (int value : {0, 90, 180, 270})
            angle->addItem(QStringLiteral("%1°").arg(value), value);
        angle->setCurrentIndex(angle->findData(rotations_[i]));
        angle->setMaximumWidth(field_width / 2);
    }
    auto* angle_row = new QHBoxLayout;
    angle_row->setSpacing(arrangement->horizontalSpacing());
    angle_row->addWidget(angles[0]);
    angle_row->addWidget(angles[1]);
    angle_row->addSpacing(12);
    auto* angle_label = new QLabel(&dialog);
    auto* keypad_label = new QLabel(titles[2], &dialog);
    keypad_label->setBuddy(angles[2]);
    angle_row->addWidget(keypad_label);
    angle_row->addWidget(angles[2]);
    angle_row->addStretch();
    appearance_fields->addRow(angle_label, angle_row);
    const auto show_rotations = [=](bool split) {
        angle_label->setText(titles[split ? 1 : 0]);
        angle_label->setBuddy(angles[split ? 1 : 0]);
        angles[0]->setVisible(!split);
        angles[1]->setVisible(split);
        keypad_label->setVisible(split);
        angles[2]->setVisible(split);
    };
    show_rotations(split_display_);
    connect(separate, &QCheckBox::toggled, &dialog, show_rotations);
    auto* timing = section(emulation, ui("Model clock"));
    auto* rate = new QComboBox(&dialog);
    rate->setObjectName("preferences-speed");
    for (int i = 0; i < speed_->count(); ++i)
        rate->addItem(speed_->itemText(i), speed_->itemData(i));
    rate->setCurrentIndex(speed_->currentIndex());
    auto* auto_acceleration = new QCheckBox(ui("Accelerate link transfers"), &dialog);
    auto_acceleration->setChecked(auto_accelerate_link_);
    timing->addRow(ui("Speed"), rate);
    timing->addRow(auto_acceleration);
    auto* pause_inactive =
        new QCheckBox(ui("Pause emulation when the window is inactive"), &dialog);
    pause_inactive->setObjectName("preferences-pause-inactive");
    pause_inactive->setChecked(pause_inactive_);
    timing->addRow(pause_inactive);
    auto* battery = section(emulation, ui("Battery"));
    battery->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    std::function<void()> apply_battery;
    if (battery_action_->isEnabled())
        apply_battery = battery_fields(battery->parentWidget(), battery);
    else {
        auto* disabled = new QComboBox(&dialog);
        disabled->addItem(ui("No ROM"));
        disabled->setEnabled(false);
        battery->addRow(ui("Battery type"), disabled);
    }

    HotkeyDraft hotkeys(section(workspace, ui("Keyboard shortcuts")), keyboard_layout_,
                        hotkey_profile_);
    auto* skins = populate_skin_choices();
    skins->setObjectName("preferences-skin");
    auto* manage_skin = manager_button(&dialog, "preferences-manage-skins", ui("Manage skins…"));
    auto* auto_skin = new QCheckBox(ui("Automatically match skin to ROM"), &dialog);
    auto_skin->setObjectName(QStringLiteral("preferences-auto-skin"));
    auto_skin->setChecked(automatic_skin_);
    appearance_fields->addRow(ui("Skin"), managed_choice(skins, manage_skin));

    auto display_draft = display_;
    bool edited_palettes = false;
    auto* palette_choice = new QComboBox(&dialog);
    palette_choice->setObjectName("preferences-lcd-colors");
    palette_choice->setIconSize(QSize(24, 16));
    auto* manage_lcd =
        manager_button(&dialog, "preferences-manage-lcd", ui("Manage color schemes…"));
    const auto fill_palettes = [&] {
        const QSignalBlocker block(palette_choice);
        palette_choice->clear();
        for (const auto& item : display_draft.palettes())
            palette_choice->addItem(lcd_swatch(item.foreground, item.background), item.name,
                                    item.id);
        palette_choice->setCurrentIndex(
            std::max(0, palette_choice->findData(display_draft.selected)));
    };
    fill_palettes();

    auto* backlight = new QCheckBox(ui("Backlight"), &dialog);
    backlight->setObjectName("preferences-backlight");
    const bool original_light = backlight_action_->isChecked();
    backlight->setChecked(original_light);
    backlight->setEnabled(backlight_action_->isEnabled());
    appearance_fields->addRow(ui("Monochrome LCD colors"),
                              managed_choice(palette_choice, manage_lcd));
    auto* appearance_options = new QHBoxLayout;
    appearance_options->addWidget(auto_skin);
    appearance_options->addSpacing(16);
    appearance_options->addWidget(backlight);
    appearance_options->addStretch();
    appearance_fields->addRow(appearance_options);
    auto* scale_form = section(workspace, ui("Scaling"));
    workspace->insertWidget(2, scale_form->parentWidget());
    scale_form->parentWidget()->setObjectName("scaling-section");
    const auto program_font = [this] {
        if (!observation().loaded)
            return ProgramFont{};
        return runtime_.call(
            [](Session& session) { return ProgramFont(session.machine().flash_image()); });
    };
    auto* scaling = new QComboBox(&dialog);
    scaling->setObjectName("pixel-scaling");
    const auto algorithm = [](const QString& name, const QString& original) {
        if (name.compare(original, Qt::CaseInsensitive) == 0)
            return original;
        return ui("%1 (%2)").arg(name, original);
    };
    scaling->addItems({algorithm(ui("Pixel coverage"), "Pixel Coverage"),
                       algorithm(ui("Nearest neighbor"), "Nearest Neighbor"),
                       algorithm(ui("Sharp pixels"), "Sharp Pixels"),
                       algorithm(ui("Smoothstep"), "Smoothstep"),
                       algorithm(ui("Scale2x"), "Scale2x"), algorithm(ui("Scale3x"), "Scale3x"),
                       algorithm(ui("Sharp bilinear"), "Sharp Bilinear")});
    scaling->setCurrentIndex(int(pixels::filter()));
    scaling->setMaximumWidth(field_width);
    scale_form->addRow(ui("Scaling algorithm"), scaling);
    // Keep every column at its stated magnification, including when the
    // dialog is resized. The middle column exposes fractional-scale sampling.
    const auto frame = observation();
    const auto screen_sample = [&] {
        auto preview = display_draft;
        preview.select(palette_choice->currentData().toString());
        preview.backlight_enabled = backlight->isChecked();
        const auto scheme = preview.current();
        Screen lcd({}, nullptr, false);
        lcd.set_palette(scheme);
        lcd.present(frame.lcd, frame.lcd_contrast_offset);
        return sample_screen(lcd.image(), scheme);
    };
    const auto lcd_image = screen_sample();
    auto* samples = new QFrame(&dialog);
    samples->setFrameShape(QFrame::StyledPanel);
    samples->setBackgroundRole(QPalette::Base);
    samples->setAutoFillBackground(true);
    auto* gallery = new QGridLayout(samples);
    gallery->setContentsMargins(6, 4, 6, 4);
    gallery->setHorizontalSpacing(10);
    // On a narrow desktop put the 1× and 1.5× samples one above the other.
    // Never shrink a sample below its captioned magnification.
    const bool compact = dialog.parentWidget()->screen()->availableGeometry().width() < 920;
    gallery->setVerticalSpacing(4);
    const auto glyph_image = sample_glyphs(program_font(), palette().text().color().rgb());
    std::array<ScalingPreview*, 3> screens{};
    for (int i = 0; i < 3; ++i) {
        const auto factor = 1.0 + i * 0.5;
        const auto label = QLocale(active_language()).toString(factor) + QStringLiteral("×");
        auto* caption = new QLabel(label, samples);
        caption->setForegroundRole(QPalette::Text);
        auto* group = gallery;
        if (compact && i == 2) {
            group = new QGridLayout;
            group->setVerticalSpacing(4);
            gallery->addLayout(group, 0, 1, 6, 1, Qt::AlignVCenter);
        }
        const int row = compact && i == 1 ? 3 : 0;
        const int column = compact ? 0 : i;
        group->addWidget(caption, row, column, Qt::AlignCenter);
        auto* lcd = new ScalingPreview(lcd_image, factor, samples);
        auto* glyphs = new ScalingPreview(glyph_image, factor, samples);
        lcd->setObjectName(QStringLiteral("scaling-lcd-%1").arg(i));
        glyphs->setObjectName(QStringLiteral("scaling-glyphs-%1").arg(i));
        lcd->setAccessibleName(ui("LCD") + " " + label);
        glyphs->setAccessibleName(ui("Glyphs") + " " + label);
        group->addWidget(lcd, row + 1, column, Qt::AlignCenter);
        group->addWidget(glyphs, row + 2, column, Qt::AlignCenter);
        screens[std::size_t(i)] = lcd;
        for (auto* sample : {lcd, glyphs})
            connect(scaling, &QComboBox::currentIndexChanged, sample, &ScalingPreview::select);
    }
    scale_form->addRow(samples);
    const auto refresh_preview = [&] {
        const auto image = screen_sample();
        for (auto* sample : screens)
            sample->set_image(image);
    };
    connect(palette_choice, &QComboBox::currentIndexChanged, &dialog, refresh_preview);
    connect(backlight, &QCheckBox::toggled, &dialog, refresh_preview);
    const auto update_skin = [&] {
        const bool automatic = auto_skin->isChecked();
        skins->setEnabled(!automatic);
        if (automatic) {
            const auto path =
                observation().loaded
                    ? match_rom_skin(rom_identity_, source_,
                                     test_mode_ ? std::string{}
                                                : acquired_rom_family(rom_identity_.sha256))
                          .path
                    : skin_path_;
            const QSignalBlocker block(skins);
            skins->setCurrentIndex(skins->findData(path));
        }
        try {
            const auto skin = load_skin(skins->currentData().toString());
            hotkeys.highlight(skin.keyboard_layout);
            display_draft.skin_foreground = QColor(skin.lcd_on);
            display_draft.skin_background = QColor(skin.lcd_off);
            display_draft.select(palette_choice->currentData().toString());
            fill_palettes();
            refresh_preview();
        } catch (const std::exception&) {
            hotkeys.highlight({});
        }
    };
    connect(skins, &QComboBox::currentIndexChanged, &dialog, update_skin);
    connect(auto_skin, &QCheckBox::toggled, &dialog, update_skin);
    update_skin();
    connect(manage_skin, &QPushButton::clicked, &dialog, [&] {
        auto selected = skins->currentData().toString();
        const bool accepted = manage_skins(&selected);
        const QSignalBlocker block(skins);
        populate_skin_choices(skins);
        if (const int index = skins->findData(selected); index >= 0)
            skins->setCurrentIndex(index);
        if (accepted)
            auto_skin->setChecked(false);
        update_skin();
    });
    connect(manage_lcd, &QPushButton::clicked, &dialog, [&] {
        display_draft.select(palette_choice->currentData().toString());
        display_draft.backlight_enabled = backlight->isChecked();
        if (manage_display_palettes(&dialog, display_draft, frame.lcd,
                                    pixels::Filter(scaling->currentIndex()))) {
            edited_palettes = true;
            if (backlight->isEnabled())
                backlight->setChecked(display_draft.backlight_enabled);
        } else if (!test_mode_) {
            // File operations in the library can survive closing the manager.
            // Preserve any earlier color edits for entries that still exist.
            auto updated = load_display_preferences().custom;
            for (auto& item : updated) {
                const auto old = std::ranges::find(display_draft.custom, item.id, &LcdPalette::id);
                if (edited_palettes && old != display_draft.custom.end()) {
                    item.foreground = old->foreground;
                    item.background = old->background;
                    item.backlight = old->backlight;
                }
            }
            display_draft.custom = std::move(updated);
        }
        fill_palettes();
        refresh_preview();
    });

    auto* status = section(workspace, ui("Status bar"));
    const std::array fields{std::pair{model_status_, ui("Processor")},
                            std::pair{profile_status_, ui("Machine profile")},
                            std::pair{rom_status_, ui("ROM file")},
                            std::pair{firmware_status_, ui("Firmware")},
                            std::pair{pc_status_, QStringLiteral("PC")},
                            std::pair{display_status_, ui("LCD power")},
                            std::pair{keyboard_status_, ui("Keyboard layout")},
                            std::pair{sd_status_, ui("SD card")},
                            std::pair{debug_status_, ui("Breakpoints")},
                            std::pair{serial_status_, QStringLiteral("3Pin")},
                            std::pair{target_status_, ui("Target speed")},
                            std::pair{speed_status_, ui("Speed")},
                            std::pair{battery_status_, ui("Battery")}};

    auto* status_list = new QListWidget(&dialog);
    status_list->setObjectName(QStringLiteral("status-order"));
    status_list->setDragDropMode(QAbstractItemView::InternalMove);
    status_list->setDefaultDropAction(Qt::MoveAction);
    for (const auto& name : status_order_) {
        auto found = std::ranges::find_if(
            fields, [&](const auto& field) { return field.first->objectName() == name; });
        if (found == fields.end())
            continue;
        auto* item = new QListWidgetItem(found->second, status_list);
        item->setData(Qt::UserRole, name);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsDragEnabled);
        const bool selected =
            found->first == serial_status_ ? show_serial_status_ : !found->first->isHidden();
        item->setCheckState(selected ? Qt::Checked : Qt::Unchecked);
    }
    status_list->setFixedHeight(status_list->sizeHintForRow(0) * std::min(8, status_list->count()) +
                                2 * status_list->frameWidth());
    auto* instructions =
        new QLabel(ui("Drag to reorder. Check items to show them in the status bar."), &dialog);
    instructions->setWordWrap(true);
    instructions->setBuddy(status_list);
    auto* status_column = new QVBoxLayout;
    status_column->setSpacing(status->verticalSpacing());
    status_column->addWidget(instructions);
    status_column->addWidget(status_list);
    status_column->addWidget(new QLabel(ui("Preview"), &dialog));
    auto* preview_scroll = new QScrollArea(&dialog);
    preview_scroll->setWidgetResizable(true);
    preview_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    preview_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    preview_scroll->setFrameShape(QFrame::NoFrame);
    preview_scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* preview_bar = new QStatusBar(preview_scroll);
    preview_bar->setSizeGripEnabled(false);
    preview_scroll->setWidget(preview_bar);
    preview_bar->setAccessibleName(ui("Preview"));
    status_column->addWidget(preview_scroll);
    status->addRow(status_column);
    QList<QLabel*> preview_fields;
    const auto preview_status = [&](bool apply = false) {
        for (auto* field : preview_fields)
            delete field;
        preview_fields.clear();
        QStringList order;
        for (int i = 0; i < status_list->count(); ++i) {
            const auto* item = status_list->item(i);
            const auto name = item->data(Qt::UserRole).toString();
            order.push_back(name);
            if (apply) {
                if (name == serial_status_->objectName()) {
                    show_serial_status_ = item->checkState() == Qt::Checked;
                    update_serial_status();
                } else if (auto* field = findChild<QLabel*>(name))
                    field->setVisible(item->checkState() == Qt::Checked);
            }
            if (item->checkState() == Qt::Checked) {
                const auto* actual = findChild<QLabel*>(name);
                auto* sample =
                    new QLabel(actual && !actual->text().isEmpty() ? actual->text() : item->text(),
                               preview_bar);
                sample->setToolTip(item->text());
                preview_bar->addPermanentWidget(sample);
                preview_fields.append(sample);
            }
        }
        if (apply)
            apply_status_order(order);
        preview_bar->setMinimumWidth(0);
        preview_bar->setMinimumWidth(preview_bar->minimumSizeHint().width());
        preview_bar->setFixedHeight(preview_bar->sizeHint().height());
        preview_scroll->setFixedHeight(preview_bar->height() +
                                       preview_scroll->horizontalScrollBar()->sizeHint().height());
    };
    connect(status_list, &QListWidget::itemChanged, &dialog,
            [&](QListWidgetItem*) { preview_status(); });
    connect(status_list->model(), &QAbstractItemModel::rowsMoved, &dialog,
            [&] { preview_status(); });
    preview_status();
    auto* storage = section(emulation, ui("Storage"));
    auto* live_refresh = storage_panel_->findChild<QCheckBox*>("storage-auto-refresh");
    auto* refresh_files = new QCheckBox(ui("Auto refresh"), &dialog);
    refresh_files->setObjectName("preferences-auto-refresh");
    refresh_files->setChecked(live_refresh->isChecked());
    storage->addRow(refresh_files);
    auto* sizes = new QComboBox(&dialog);
    sizes->addItems(
        {ui("Binary units (KiB, MiB)"), ui("Decimal units (KB, MB)"), ui("Exact bytes")});
    sizes->setCurrentIndex(storage_size_style_);
    sizes->setMaximumWidth(2 * field_width);
    storage->addRow(ui("Size format"), sizes);
    auto* encoding = new QComboBox(&dialog);
    for (const auto& codec : filename_codecs)
        encoding->addItem(!codec.name
                              ? ui("Escaped bytes")
                              : (codec.windows_page == 65001 ? ui("Automatic (UTF-8)")
                                                             : QString::fromLatin1(codec.name)));
    encoding->setCurrentIndex(filename_encoding_);
    encoding->setMaximumWidth(2 * field_width);
    storage->addRow(ui("Filename encoding"), encoding);
    auto* personal = section(general, ui("Personal data directory"));
    auto* personal_path = new QLabel(QDir::toNativeSeparators(personalization_root()), &dialog);
    personal_path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    personal_path->setWordWrap(true);
    personal->addRow(personal_path);
    auto* usage = new QLabel(&dialog);
    usage->setObjectName("preferences-data-size");
    show_folder_usage(usage, personalization_root());
    personal->addRow(ui("Space used"), usage);
    auto* portable = new QCheckBox(ui("Use portable settings"), &dialog);
    portable->setObjectName("preferences-portable");
    portable->setChecked(portable_after_restart());
    portable->setEnabled(portable_preferences() == portable_after_restart());
    personal->addRow(portable);
    bool copy_data = false;
    connect(portable, &QCheckBox::toggled, &dialog, [&](bool enabled) {
        if (enabled == portable_preferences())
            return;
        const auto prompt =
            enabled ? ui("Copy settings and personal data to the user folder beside Emu98?")
                    : ui("Copy settings and personal data to the system user folder?");
        const auto reply = QMessageBox::question(
            &dialog, ui("Use portable settings"),
            prompt + QStringLiteral("\n\n") +
                ui("Copying replaces the settings and data there. ROMs and snapshots stay where "
                   "they are. Restart Emu98 to switch folders."),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Cancel);
        if (reply == QMessageBox::Cancel) {
            const QSignalBlocker block(portable);
            portable->setChecked(!enabled);
        }
        copy_data = reply == QMessageBox::Yes;
    });
    auto* open_personal = new QPushButton(ui("Open directory"), &dialog);
    auto* backup_personal = new QPushButton(ui("Export…"), &dialog);
    auto* restore_personal = new QPushButton(ui("Import…"), &dialog);
    backup_personal->setObjectName(QStringLiteral("personalization-export"));
    restore_personal->setObjectName(QStringLiteral("personalization-import"));
    open_personal->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    const auto personal_tip = ui("Includes user skins, LCD schemes, layouts, settings and history, "
                                 "but not ROM or save-state files.");
    backup_personal->setToolTip(personal_tip);
    restore_personal->setToolTip(personal_tip);
    open_personal->setToolTip(personal_path->text());
    auto* transfer_buttons = new QHBoxLayout;
    transfer_buttons->setSpacing(8);
    backup_personal->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    restore_personal->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    transfer_buttons->addWidget(open_personal);
    transfer_buttons->addWidget(backup_personal);
    transfer_buttons->addWidget(restore_personal);
    transfer_buttons->addStretch();
    personal->addRow(transfer_buttons);
    connect(open_personal, &QPushButton::clicked, &dialog, [] {
        const auto path = personalization_root();
        if (QDir().mkpath(path))
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    connect(backup_personal, &QPushButton::clicked, &dialog, [&] {
        auto path = QFileDialog::getSaveFileName(&dialog, ui("Export personal data…"),
                                                 file_dialog_directory(),
                                                 ui("Emu98 personal data (*.e98data)"));
        if (path.isEmpty())
            return;
        if (!path.endsWith(QStringLiteral(".e98data"), Qt::CaseInsensitive))
            path += QStringLiteral(".e98data");
        try {
            (void)load_display_preferences();
            migrate_workspace_resources();
            store_preferences();
            write_resource(path, export_personalization());
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Personalization"), localized_error(e.what()));
        }
    });
    connect(restore_personal, &QPushButton::clicked, &dialog, [&] {
        const auto path = QFileDialog::getOpenFileName(&dialog, ui("Import personal data…"),
                                                       file_dialog_directory(),
                                                       ui("Emu98 personal data (*.e98data)"));
        if (path.isEmpty() ||
            QMessageBox::question(&dialog, ui("Personalization"),
                                  ui("Replace your personal data and settings on the next startup? "
                                     "Close all Emu98 windows before restarting.")) !=
                QMessageBox::Yes)
            return;
        try {
            QProgressDialog progress(ui("Validating personal data…"), QString{}, 0, 0, &dialog);
            progress.setWindowTitle(ui("Personalization"));
            progress.setWindowModality(Qt::WindowModal);
            progress.setCancelButton(nullptr);
            progress.setWindowFlag(Qt::WindowCloseButtonHint, false);
            progress.setMinimumDuration(0);
            progress.show();
            auto task = std::async(std::launch::async, [path] {
                stage_personalization(read_resource(path, 96 * 1024 * 1024));
            });
            QEventLoop ready;
            QTimer poll;
            connect(&poll, &QTimer::timeout, &ready, [&] {
                if (task.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                    ready.quit();
            });
            poll.start(25);
            ready.exec();
            progress.hide();
            task.get();
            QMessageBox::information(
                &dialog, ui("Personalization"),
                ui("Personal data will be restored the next time Emu98 starts."));
        } catch (const std::exception& e) {
            QMessageBox::warning(&dialog, ui("Personalization"), localized_error(e.what()));
        }
    });
    auto* scripts = section(emulation, ui("Lua scripts"));
    auto* lock_keys = new QCheckBox(ui("Disable calculator input while running a script"), &dialog);
    lock_keys->setObjectName(QStringLiteral("disable-script-keys"));
    lock_keys->setChecked(lock_script_keys_);
    scripts->addRow(lock_keys);
    ScriptLimitDraft script_limits(settings);
    auto* limits = new QPushButton(ui("Execution limits…"), &dialog);
    limits->setObjectName("preferences-script-limits");
    limits->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    scripts->addRow(limits);
    connect(limits, &QPushButton::clicked, &dialog, [&] { script_limits.edit(&dialog); });
    auto* recording = section(general, ui("GIF recording"));
    general->insertWidget(2, recording->parentWidget());
    auto* fps = new QComboBox(&dialog);
    fps->setObjectName("preferences-gif-fps");
    for (int value : {5, 10, 20, 25})
        fps->addItem(QStringLiteral("%1 fps").arg(value), value);
    fps->setCurrentIndex(fps->findData(gif_fps_));
    auto* scale = new QSpinBox(&dialog);
    scale->setObjectName("preferences-gif-scale");
    scale->setRange(1, 4);
    scale->setValue(gif_scale_);
    scale->setSuffix(QStringLiteral("×"));
    recording->addRow(ui("Frame rate"), paired(fps, ui("GIF scale"), scale));
    auto* skip = new QSpinBox(&dialog);
    skip->setObjectName("preferences-gif-skip");
    skip->setRange(0, 9);
    skip->setValue(gif_skip_);
    recording->addRow(ui("Frames to skip"), skip);
    auto* follow = new QCheckBox(ui("Follow PC"), &dialog);
    follow->setObjectName("preferences-follow-pc");
    follow->setChecked(follow_pc_->isChecked());
    auto* logging = section(emulation, ui("Debug"));
    logging->addRow(follow);
    auto* reveal = new QCheckBox(ui("Show disassembly when a breakpoint is hit"), &dialog);
    reveal->setObjectName("preferences-reveal-breakpoint");
    reveal->setChecked(show_breakpoint_);
    logging->addRow(reveal);
    auto* debug_interval = new QSpinBox(&dialog);
    debug_interval->setObjectName("preferences-debug-refresh");
    debug_interval->setRange(50, 5000);
    debug_interval->setSingleStep(50);
    debug_interval->setSuffix(" ms");
    debug_interval->setValue(debug_refresh_ms_);
    logging->addRow(ui("Debugger refresh interval"), debug_interval);
    auto* severity = new QComboBox(&dialog);
    severity->addItems({ui("Debug"), ui("Information"), ui("Warning"), ui("Error")});
    severity->setCurrentIndex(int(log_level_));
    severity->setMaximumWidth(field_width);
    logging->addRow(ui("Minimum log level"), severity);

    auto* wrap = new QCheckBox(ui("Word wrap"), &dialog);
    wrap->setObjectName("editor-word-wrap");
    wrap->setChecked(settings.value("editor/wordWrap", false).toBool());
    section(editor_form, ui("Display"))->addRow(wrap);
    auto* colors = section(editor_form, ui("Color schemes"));
    colors->parentWidget()->setObjectName("editor-color-section");
    edit_colors(colors, draft, editor_language, program_font);
    auto* py_form = section(editor_form, QStringLiteral("MicroPython"));
    py_form->parentWidget()->setObjectName("editor-python-section");
    auto* inlay = new QCheckBox(ui("Show inferred Python types inline"), &dialog);
    inlay->setObjectName("editor-inlay-types");
    inlay->setChecked(settings.value("editor/inlayTypes", true).toBool());
    py_form->addRow(inlay);

    auto* external = section(editor_form, ui("External editor"));
    auto* executable =
        new QLineEdit(settings.value("editor/externalExecutable").toString(), &dialog);
    executable->setObjectName("editor-external-executable");
    executable->setClearButtonEnabled(true);
    auto* browse = new QPushButton(editor_icon(palette(), ToolIcon::open), {}, &dialog);
    browse->setObjectName("editor-external-browse");
    browse->setToolTip(ui("Select an executable"));
    browse->setAccessibleName(browse->toolTip());
    browse->setAutoDefault(false);
    const int height = std::max(executable->sizeHint().height(), browse->sizeHint().height());
    browse->setFixedSize(height, height);
    executable->setFixedHeight(height);
    auto* path_row = new QHBoxLayout;
    path_row->setSpacing(6);
    path_row->addWidget(executable, 1);
    path_row->addWidget(browse);
    external->addRow(ui("Executable"), path_row);
    auto* arguments = new QLineEdit(settings.value("editor/externalArguments").toString(), &dialog);
    arguments->setObjectName("editor-external-arguments");
    arguments->setPlaceholderText(QStringLiteral("%f"));
    arguments->setToolTip(ui("%f = file path, %l = line, %c = column. If omitted, the file path "
                             "is appended."));
    external->addRow(ui("Command line arguments"), arguments);
    connect(browse, &QPushButton::clicked, &dialog, [&] {
        const auto selected =
            QFileDialog::getOpenFileName(&dialog, ui("Select an executable"), executable->text());
        if (!selected.isEmpty())
            executable->setText(QDir::toNativeSeparators(selected));
    });

    const auto tip = [](QFormLayout* group, QWidget* control, const QString& hint) {
        control->setToolTip(hint);
        if (auto* label = group->labelForField(control))
            label->setToolTip(hint);
    };
    tip(scale_form, scaling,
        ui("Scale the LCD and native BASIC glyphs. Screenshots and recordings keep the original "
           "pixels."));
    language->setToolTip(ui("Change the language of menus, dialogs and help."));
    reopen->setToolTip(ui("Load the last ROM when Emu98 starts without a file."));
    auto_skin->setToolTip(ui("Select a skin using the ROM model and SD slot."));
    auto_acceleration->setToolTip(ui("Temporarily speed up emulation during link transfers."));
    tip(storage, sizes, ui("Choose how file sizes and free space are displayed."));
    tip(storage, encoding, ui("Decode calculator filenames without renaming files."));
    tip(recording, fps, ui("More frames per second make motion smoother and increase file size."));
    tip(recording, scale, ui("Multiply the width and height of each recorded frame."));
    tip(logging, severity, ui("Hide messages below this severity in the session log."));
    // Use one control grid across pages. The two-line skin delegate needs a
    // taller row, but its right edge and the manager column stay aligned.
    const int row_height =
        std::max({executable->sizeHint().height(), language->sizeHint().height(),
                  manage_layout->sizeHint().height(), scale->sizeHint().height()});
    const int compact_width = std::max({fps->sizeHint().width(), minutes->sizeHint().width(),
                                        debug_interval->sizeHint().width(), 96});
    const int combo_width = std::max(field_width, scaling->sizeHint().width() + 8);
    for (auto* box : dialog.findChildren<QComboBox*>()) {
        const bool short_field = box == fps || std::ranges::find(angles, box) != angles.end();
        const int h = box == skins ? std::max(row_height, skins->sizeHint().height()) : row_height;
        box->setFixedSize(short_field ? compact_width : combo_width, h);
        if (!short_field)
            box->view()->setMinimumWidth(combo_width);
    }
    for (auto* spin : {minutes, keep, scale, skip, debug_interval})
        spin->setFixedSize(compact_width, row_height);
    for (auto* button : dialog.findChildren<QPushButton*>()) {
        if (button->text().isEmpty() && !button->icon().isNull())
            button->setFixedSize(row_height, row_height);
    }
    executable->setFixedSize(combo_width, row_height);
    arguments->setFixedSize(combo_width, row_height);
    path_row->addStretch();
    QHash<QWidget*, int> columns;
    for (auto* form : std::as_const(forms)) {
        int& column = columns[form->parentWidget()->parentWidget()];
        for (int row = 0; row < form->rowCount(); ++row) {
            auto* label = form->itemAt(row, QFormLayout::LabelRole);
            if (label && label->widget())
                column = std::max(column, label->widget()->sizeHint().width());
        }
    }
    for (auto* form : std::as_const(forms)) {
        const int column = columns.value(form->parentWidget()->parentWidget());
        for (int row = 0; row < form->rowCount(); ++row) {
            auto* label = form->itemAt(row, QFormLayout::LabelRole);
            auto* caption = label ? qobject_cast<QLabel*>(label->widget()) : nullptr;
            if (caption) {
                caption->setMinimumWidth(column);
                caption->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            }
        }
    }
    nav->setFixedWidth(std::max(142, nav->sizeHintForColumn(0) + 2 * nav->spacing()));
    connect(nav, &QListWidget::currentRowChanged, stack, &QStackedWidget::setCurrentIndex);
    nav->setCurrentRow(editor_language.isEmpty() ? 0 : nav->count() - 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    auto* editor_warning = input_warning(executable);
    const auto validate_editor = [&] {
        const auto path = executable->text().trimmed();
        const bool valid = path.isEmpty() || !QStandardPaths::findExecutable(path).isEmpty();
        show_input_warning(executable, editor_warning,
                           valid ? QString{}
                                 : ui("Select an executable file or enter a command "
                                      "available on PATH."));
        buttons->button(QDialogButtonBox::Ok)->setEnabled(valid);
    };
    connect(executable, &QLineEdit::textChanged, &dialog, validate_editor);
    // Include the actual gallery, sidebar and native button sizes when fitting
    // the window. Fixed sample magnifications must survive font and DPI changes.
    dialog.ensurePolished();
    const auto margin = layout->contentsMargins();
    const auto chrome =
        QSize(nav->width() + content->spacing() + margin.left() + margin.right(),
              buttons->sizeHint().height() + layout->spacing() + margin.top() + margin.bottom());
    const auto fit = QSize(workspace->parentWidget()->minimumSizeHint().width() +
                               style()->pixelMetric(QStyle::PM_ScrollBarExtent),
                           arrangement->parentWidget()->minimumSizeHint().height() +
                               appearance_fields->parentWidget()->minimumSizeHint().height() +
                               scale_form->parentWidget()->minimumSizeHint().height() +
                               3 * workspace->spacing() + 12) +
                     chrome;
    size_desktop_window(dialog, QSize(740, 480), QSize(940, 680).expandedTo(fit));
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            if (auto_skin->isChecked()) {
                if (!automatic_skin_)
                    use_automatic_skin();
            } else if (const auto path = skins->currentData().toString();
                       !path.isEmpty() && (automatic_skin_ || path != skin_path_)) {
                select_manual_skin(path);
            }
            update_skin_checks();
            if (const auto ref = hotkeys.save(keyboard_layout_, !test_mode_); !ref.isEmpty())
                select_hotkeys(ref, true);
            if (layout_choice->currentIndex() > 0) {
                for (auto* action : layout_menu_->actions()) {
                    if (action->data() == layout_choice->currentData()) {
                        action->trigger();
                        break;
                    }
                }
            }
            if (separate->isChecked() != split_display_ &&
                (layout_choice->currentIndex() == 0 ||
                 separate->isChecked() != split_display_before))
                set_split_display(separate->isChecked());
            for (std::size_t i = 0; i < angles.size(); ++i)
                if (angles[i]->currentData().toInt() != rotations_[i] &&
                    (i != 0) == separate->isChecked())
                    set_rotation(int(i), angles[i]->currentData().toInt());
            speed_->setCurrentIndex(rate->currentIndex());
            if (edited_palettes)
                display_.custom = display_draft.custom;
            if (const auto id = palette_choice->currentData().toString();
                edited_palettes || id != display_.selected)
                select_lcd_palette(id);
            if (edited_palettes && !test_mode_)
                save_display_preferences(display_, true);
            if (backlight->isEnabled() && backlight->isChecked() != original_light &&
                backlight->isChecked() != backlight_action_->isChecked())
                toggle_backlight();
            follow_pc_->setChecked(follow->isChecked());
            if (!test_mode_)
                settings.setValue("window/follow-pc", follow->isChecked());
            live_refresh->setChecked(refresh_files->isChecked());
            if (apply_battery)
                apply_battery();
            preview_status(true);
            auto_accelerate_link_ = auto_acceleration->isChecked();
            runtime_.set_host_acceleration(auto_accelerate_link_);
            if (serial_link_)
                serial_link_->set_auto_acceleration(
                    auto_accelerate_link_ || (serial_peer_ && serial_peer_->auto_accelerate_link_));
            storage_size_style_ = sizes->currentIndex();
            filename_encoding_ = encoding->currentIndex();
            storage_panel_->set_display_options(storage_size_style_, filename_encoding_);
            gif_fps_ = fps->currentData().toInt();
            gif_scale_ = scale->value();
            gif_skip_ = skip->value();
            show_breakpoint_ = reveal->isChecked();
            debug_refresh_ms_ = debug_interval->value();
            debug_workspace_->set_refresh_interval(debug_refresh_ms_);
            pause_inactive_ = pause_inactive->isChecked();
            lock_script_keys_ = lock_keys->isChecked();
            log_level_ = LogLevel(severity->currentIndex());
            rebuild_log();
            if (!test_mode_) {
                settings.setValue(QStringLiteral("startup/reopen"), reopen->isChecked());
                settings.setValue(QStringLiteral("storage/size-style"), storage_size_style_);
                settings.setValue(QStringLiteral("storage/filename-encoding"), filename_encoding_);
                settings.setValue(QStringLiteral("recording/fps"), gif_fps_);
                settings.setValue(QStringLiteral("recording/scale"), gif_scale_);
                settings.setValue("recording/skip", gif_skip_);
                settings.setValue("debug/reveal-breakpoint", show_breakpoint_);
                settings.setValue("debug/refresh-ms", debug_refresh_ms_);
                settings.setValue("window/pause-inactive", pause_inactive_);
                settings.setValue("ui/theme", theme->currentData().toString());
                settings.setValue("autosave/enabled", autosave_enabled->isChecked());
                settings.setValue("autosave/minutes", minutes->value());
                settings.setValue("autosave/keep", keep->value());
                autosave_keep_ = keep->value();
                if (autosave_enabled->isChecked()) {
                    if (!autosave_timer_.isActive() ||
                        autosave_timer_.interval() != 60000 * minutes->value())
                        autosave_timer_.start(60000 * minutes->value());
                } else {
                    autosave_timer_.stop();
                }
                script_limits.save(settings);
                settings.setValue(QStringLiteral("script/lock-input"), lock_script_keys_);
                settings.setValue(QStringLiteral("log/level"), int(log_level_));
                store_preferences();
            }
            save_colors(draft);
            pixels::filter() = pixels::Filter(scaling->currentIndex());
            if (!test_mode_)
                settings.setValue("display/pixelScaling",
                                  scaling->currentIndex() + (scaling->currentIndex() >= 2 ? 1 : 0));
            for (auto* widget : QApplication::allWidgets()) {
                if (dynamic_cast<Screen*>(widget))
                    widget->update();
                if (auto* edit = dynamic_cast<CodeEditor*>(widget))
                    edit->viewport()->update();
            }
            if (!test_mode_) {
                settings.setValue("editor/inlayTypes", inlay->isChecked());
                settings.setValue("editor/wordWrap", wrap->isChecked());
                settings.setValue("editor/externalExecutable", executable->text().trimmed());
                settings.setValue("editor/externalArguments", arguments->text());
            }
            for (auto* widget : QApplication::allWidgets())
                if (auto* editor = dynamic_cast<CodeEditor*>(widget)) {
                    editor->set_type_hints(inlay->isChecked());
                    editor->set_word_wrap(wrap->isChecked());
                }
            (void)set_ui_language(language->currentData().toString(), !test_mode_);
            if (!test_mode_) {
                settings.sync();
                if (settings.status() != AppSettings::NoError)
                    throw Fault("Cannot save preferences");
                if (portable->isEnabled() && portable->isChecked() != portable_preferences())
                    switch_preferences_on_restart(portable->isChecked(), copy_data);
                apply_saved_theme();
            }
            refresh();
            dialog.accept();
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, ui("Preferences…"), localized_error(error.what()));
        }
    });
    dialog.exec();
    if (calculator_)
        calculator_->setFocus(Qt::OtherFocusReason);
}

void CalculatorWindow::show_manual(const QString& topic, const QString& symbol) {
    desktop::show_manual(this, topic, symbol);
}

void CalculatorWindow::rom_wizard() {
    const bool running = observation().running;
    set_running(false);
    auto selected = select_rom(this, test_mode_);
    set_running(running);
    if (selected)
        load_path(selected->path, std::move(selected->machine));
}

void CalculatorWindow::rom_information() {
    const auto observed = observation();
    if (observed.loaded)
        show_rom_information(this, rom_identity_, source_, &observed.profile);
}

void CalculatorWindow::choose_open() {
    const bool running = observation().running;
    set_running(false);
    auto selected = open_rom_file(this);
    set_running(running);
    if (selected)
        load_path(selected->path, std::move(selected->machine));
}

void CalculatorWindow::load_path(const QString& path, std::unique_ptr<Machine> inspected) {
    const bool running = observation().running;
    set_running(false);
    try {
        if (!confirm_discard()) {
            set_running(running);
            return;
        }
        if (!inspected)
            inspected = open_image(path);
        if (!finish_recording(true)) {
            set_running(running);
            return;
        }
        stop_gif();
        disconnect_serial();
        runtime_.call([next = std::move(inspected)](Session& session) mutable {
            session.replace(std::move(next));
        });
        recording_keys_ = false;
        recording_.clear();
        source_ = QFileInfo(path).absoluteFilePath();
        update_identity();
        if (automatic_skin_)
            apply_rom_skin();
        storage_panel_->invalidate();
        memory_->clear();
        breakpoint_address_->clear();
        breakpoint_condition_->clear();
        remember_path(path);
        update_actions();
        note(ui("Opened %1.").arg(QFileInfo(path).fileName()));
        calculator_->setFocus(Qt::OtherFocusReason);
        set_running(true);
    } catch (const std::exception& e) {
        note(localized_error(e.what()));
        QMessageBox::critical(this, ui("Unable to open flash"), localized_error(e.what()));
        set_running(running);
    }
}

void CalculatorWindow::remember_path(const QString& path) {
    if (test_mode_)
        return;
    AppSettings settings;
    auto recent = settings.value(QStringLiteral("recentBackups")).toStringList();
    const auto absolute = QFileInfo(path).absoluteFilePath();
    recent.removeAll(absolute);
    recent.prepend(absolute);
    while (recent.size() > 8)
        recent.removeLast();
    settings.setValue(QStringLiteral("recentBackups"), recent);
    publish_recent_roms(recent, absolute);
    refresh_recent_list();
}

void CalculatorWindow::rebuild_recent() {
    recent_menu_->clear();
    if (!test_mode_) {
        const AppSettings settings;
        const auto recent = settings.value(QStringLiteral("recentBackups")).toStringList();
        for (const auto& path : recent) {
            auto* action = recent_menu_->addAction(
                recent_label(path).replace(QLatin1Char('&'), QStringLiteral("&&")), this,
                [this, path] { load_path(path); });
            action->setToolTip(path);
            action->setEnabled(QFileInfo(path).isFile());
        }
        if (!recent.isEmpty()) {
            recent_menu_->addSeparator();
            recent_menu_->addAction(ui("Clear recent backups"), this, [this] {
                AppSettings recent_settings;
                recent_settings.remove(QStringLiteral("recentBackups"));
                publish_recent_roms({});
                refresh_recent_list();
                rebuild_recent();
            });
            return;
        }
    }
    recent_menu_->addAction(ui("No recent backups"))->setEnabled(false);
}

// Conversion is a host-only operation. It does not need a ROM, and locking
// the source prevents copying a live writable attachment behind its back.
namespace {
QString image_destination(QWidget* parent, const QString& title, const QString& initial,
                          bool vhd_allowed) {
    const auto raw = ui("SD image (*.img)");
    const auto vhd = ui("Fixed VHD (*.vhd)");
    QFileDialog picker(parent, title, initial, vhd_allowed ? raw + ";;" + vhd : raw);
    picker.setAcceptMode(QFileDialog::AcceptSave);
    // Confirmation must name the actual file, after the selected type is applied.
    picker.setOption(QFileDialog::DontConfirmOverwrite);
    const auto bind_name = [&](const QString& path, const QString& filter) {
        return sd_image_name(path, filter == vhd);
    };
    QObject::connect(&picker, &QFileDialog::filterSelected, &picker, [&](const QString& filter) {
        const auto files = picker.selectedFiles();
        if (!files.isEmpty() && !QFileInfo(files.front()).isDir())
            picker.selectFile(bind_name(files.front(), filter));
    });
    while (picker.exec() == QDialog::Accepted) {
        const auto path = bind_name(picker.selectedFiles().first(), picker.selectedNameFilter());
        if (!QFileInfo::exists(path))
            return path;
        if (QMessageBox::question(
                parent, title, ui("Replace %1?").arg(QDir::toNativeSeparators(path)),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
            return path;
    }
    return {};
}
struct ImageOutput {
    QString target;
    QTemporaryDir stage;
    std::filesystem::path temporary;
    OutputStamp previous;
    explicit ImageOutput(const QString& path)
        : target(path), stage(QFileInfo(path).absolutePath() + "/.emu98-XXXXXX"), previous(path) {
        if (!stage.isValid())
            throw Fault(stage.errorString().toStdString());
        temporary =
            std::filesystem::path(stage.filePath(QFileInfo(path).fileName()).toStdU16String());
        validate();
    }
    void validate() const {
        if (OutputStamp(target) != previous)
            throw Fault(ui("The file has changed. Reopen it or use Save as.").toStdString());
        FileSdImage::check_export_target(std::filesystem::path(target.toStdU16String()));
    }
    void commit() const {
        validate();
        std::filesystem::rename(temporary, std::filesystem::path(target.toStdU16String()));
    }
};
} // namespace
void CalculatorWindow::convert_sd_image() {
    const auto source =
        QFileDialog::getOpenFileName(this, ui("Convert SD image…"), file_dialog_directory(),
                                     ui("SD images (*.img *.bin *.vhd);;All files (*)"));
    if (source.isEmpty())
        return;
    const auto initial = QFileInfo(source).absolutePath() + "/" +
                         QFileInfo(source).completeBaseName() + "-converted.img";
    const auto destination = image_destination(this, ui("Convert SD image…"), initial, true);
    if (destination.isEmpty())
        return;
    if (QFileInfo(source) == QFileInfo(destination)) {
        QMessageBox::warning(this, ui("SD card"), ui("Choose a different output file."));
        return;
    }
    try {
        const auto output = std::make_shared<ImageOutput>(destination);
        if (destination.endsWith(".vhd", Qt::CaseInsensitive) &&
            QMessageBox::question(
                this, ui("SD card"),
                ui("A fixed VHD reserves its full capacity on disk. Continue?")) !=
                QMessageBox::Yes)
            return;
        new BackgroundTask(
            statusBar(), ui("Converting SD image"), QDir::toNativeSeparators(destination),
            [source, output](const auto& progress) {
                FileSdImage::convert(std::filesystem::path(source.toStdU16String()),
                                     output->temporary, progress);
            },
            [this, output](bool cancelled, const QString& error) {
                if (cancelled)
                    return;
                try {
                    if (!error.isEmpty())
                        throw Fault(error.toStdString());
                    output->commit();
                    note(ui("SD image converted and verified."));
                } catch (const std::exception& e) {
                    QMessageBox::warning(this, ui("SD card"), localized_error(e.what()));
                }
            });
    } catch (const std::exception& e) {
        QMessageBox::warning(this, ui("SD card"), localized_error(e.what()));
    }
}

bool CalculatorWindow::save_sd() {
    const bool running = observation().running;
    set_running(false);
    if (observation().sd_busy) {
        set_running(running);
        return false;
    }
    const auto path =
        image_destination(this, ui("Export SD image…"), file_dialog_directory(), false);
    bool ok = false;
    if (!path.isEmpty()) {
        try {
            if (observation().sd_file_backed) {
                const auto target = std::make_shared<ImageOutput>(path);
                storage_busy(true);
                storage_panel_->set_available(false);
                resume_after_storage_ = running;
                try {
                    new BackgroundTask(
                        statusBar(), ui("Exporting…"), QDir::toNativeSeparators(path),
                        [this, target](const auto& progress) {
                            runtime_.call([&](Session& session) {
                                const auto* sd = session.machine().sd();
                                if (!sd || !sd->present() || sd->busy())
                                    throw Fault("SD card is unavailable or transferring");
                                sd->export_file_image(target->temporary, progress);
                            });
                        },
                        [this, target](bool cancelled, const QString& error) {
                            QString issue = error;
                            if (!cancelled && error.isEmpty()) {
                                try {
                                    target->commit();
                                    runtime_.call([](Session& session) {
                                        session.machine().mark_sd_saved();
                                    });
                                    note(ui("Exported a new SD image."));
                                } catch (const std::exception& e) {
                                    issue = localized_error(e.what());
                                }
                            }
                            storage_busy(false);
                            if (!issue.isEmpty())
                                QMessageBox::warning(this, ui("Export refused"), issue);
                        });
                } catch (...) {
                    storage_busy(false);
                    throw;
                }
                return true;
            }
            const ImageOutput output(path);
            runtime_.call([&](Session& session) {
                const auto* sd = session.machine().sd();
                if (!sd || !sd->present() || sd->busy())
                    throw Fault("SD card is unavailable or transferring");
                if (const auto* sparse = sd->sparse_image()) {
                    sparse->save_raw(output.temporary);
                } else {
                    write_export(QString::fromStdU16String(output.temporary.u16string()),
                                 sd->image());
                }
            });
            output.commit();
            runtime_.call([](Session& session) { session.machine().mark_sd_saved(); });
            note(ui("Exported a new SD image."));
            ok = true;
        } catch (const std::exception& error) {
            QMessageBox::warning(this, ui("Export refused"), localized_error(error.what()));
        }
    }
    set_running(running);
    return ok;
}
bool CalculatorWindow::confirm_sd_discard() {
    if (observation().sd_file_backed) {
        try {
            runtime_.call([](Session& session) {
                if (const auto* sd = session.machine().sd())
                    sd->flush_media();
            });
            return true;
        } catch (const std::exception& error) {
            QMessageBox::warning(this, ui("SD card"), localized_error(error.what()));
            return false;
        }
    }
    if (!observation().sd_modified)
        return true;
    const auto answer = QMessageBox::warning(
        this, ui("Unsaved SD card"),
        ui("The virtual SD card has changed. Export it before replacing or closing it?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Save)
        return save_sd();
    return answer == QMessageBox::Discard;
}
std::optional<CalculatorWindow::SdAction> CalculatorWindow::choose_sd_action(const QString& path) {
    const auto capacity =
        FileSdImage::open(std::filesystem::path(path.toStdU16String()), false)->size();
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("sd-open-mode"));
    dialog.setWindowTitle(ui("Insert SD image…"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* heading = new QLabel(
        QFileInfo(path).fileName() + QStringLiteral(" (%1)").arg(display_size(capacity)), &dialog);
    heading->setTextFormat(Qt::PlainText);
    heading->setWordWrap(true);
    auto font = heading->font();
    font.setBold(true);
    heading->setFont(font);
    layout->addWidget(heading);
    std::optional<SdAction> selected;
    const auto add = [&](SdAction action, const QString& id, QStyle::StandardPixmap icon,
                         const QString& name, const QString& description) {
        auto* button = choice_link(layout, id, icon, name, description);
        connect(button, &QPushButton::clicked, &dialog, [&, action] {
            selected = action;
            dialog.accept();
        });
    };
    add(SdAction::readonly, QStringLiteral("sd-open-readonly"), QStyle::SP_DialogOpenButton,
        ui("Read-only"), ui("The calculator cannot write to this card."));
    add(SdAction::direct, QStringLiteral("sd-open-direct"), QStyle::SP_DriveHDIcon,
        ui("Read/write"), ui("Changes are saved directly to the SD image."));
    auto* cancel = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    connect(cancel, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(cancel);
    dialog.exec();
    return selected;
}

void CalculatorWindow::change_sd(SdAction mode, const QString& supplied) {
    if (observation().profile.id == giii_sh4a_research.id)
        return;
    if (!observation().loaded || serial_connected() || import_future_ || storage_dialog_active_)
        return;
    const bool running = observation().running;
    set_running(false);
    try {
        std::filesystem::path backing_path;
        std::shared_ptr<ImageOutput> output;
        u64 capacity = 0;
        const bool chose_access = mode == SdAction::choose;
        if (chose_access) {
            const auto chosen = choose_sd_action(supplied);
            if (!chosen) {
                set_running(running);
                return;
            }
            mode = *chosen;
        }
        if (mode == SdAction::create) {
            bool ok = false;
            const QStringList sizes{
                QStringLiteral("16 MiB"),        QStringLiteral("32 MiB"),
                QStringLiteral("64 MiB"),        QStringLiteral("128 MiB"),
                QStringLiteral("256 MiB"),       QStringLiteral("512 MiB"),
                QStringLiteral("1 GiB"),         QStringLiteral("2 GiB"),
                QStringLiteral("4 GiB (SDHC)"),  QStringLiteral("8 GiB (SDHC)"),
                QStringLiteral("16 GiB (SDHC)"), QStringLiteral("32 GiB (SDHC)")};
            const auto selected = QInputDialog::getItem(this, ui("Create formatted SD card"),
                                                        ui("Capacity"), sizes, 1, false, &ok);
            if (!ok) {
                set_running(running);
                return;
            }
            const int index = int(sizes.indexOf(selected));
            if (index < 0 || index > 11)
                throw Fault("Invalid card capacity");
            capacity = u64{16} * 1024 * 1024 << unsigned(index);
            const auto path = image_destination(this, ui("Create formatted SD card"),
                                                file_dialog_directory(), true);
            if (path.isEmpty()) {
                set_running(running);
                return;
            }
            output = std::make_shared<ImageOutput>(path);
            backing_path = std::filesystem::path(path.toStdU16String());
        } else if (mode != SdAction::eject) {
            const auto path = supplied.isEmpty()
                                  ? QFileDialog::getOpenFileName(
                                        this, ui("Insert SD image…"), file_dialog_directory(),
                                        ui("SD images (*.img *.bin *.vhd);;All files (*)"))
                                  : supplied;
            if (path.isEmpty()) {
                set_running(running);
                return;
            }
            backing_path = std::filesystem::path(path.toStdU16String());
        }
        const bool writing = mode == SdAction::create || mode == SdAction::direct;
        const auto key = QStringLiteral("sd/hide-write-warning");
        AppSettings settings;
        // The access chooser already explains that changes go to this image.
        if (writing && !chose_access && !settings.value(key, false).toBool()) {
            QDialog confirm(this);
            confirm.setObjectName(QStringLiteral("sd-write-warning"));
            confirm.setWindowTitle(ui("SD card"));
            auto* layout = new QVBoxLayout(&confirm);
            auto* body = new QHBoxLayout;
            auto* icon = new QLabel(&confirm);
            icon->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxInformation).pixmap(32, 32));
            body->addWidget(icon);
            auto* message = new QLabel(ui("Changes are saved directly to the SD image."), &confirm);
            message->setWordWrap(true);
            message->setMinimumWidth(280);
            body->addWidget(message, 1);
            layout->addLayout(body);
            layout->addSpacing(8);
            auto* footer = new QHBoxLayout;
            auto* skip = new QCheckBox(ui("Don't show again"), &confirm);
            footer->addWidget(skip);
            footer->addStretch();
            auto* buttons =
                new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &confirm);
            connect(buttons, &QDialogButtonBox::accepted, &confirm, &QDialog::accept);
            connect(buttons, &QDialogButtonBox::rejected, &confirm, &QDialog::reject);
            footer->addWidget(buttons);
            layout->addLayout(footer);
            if (confirm.exec() != QDialog::Accepted) {
                set_running(running);
                return;
            }
            if (skip->isChecked())
                settings.setValue(key, true);
        }
        if (!confirm_sd_discard()) {
            set_running(running);
            return;
        }
        release_inputs();
        const auto attach = [this, backing_path, mode] {
            auto file = backing_path.empty()
                            ? nullptr
                            : FileSdImage::open(backing_path, mode != SdAction::readonly);
            const auto size = file ? file->size() : 0;
            runtime_.call([&](Session& session) {
                if (file)
                    session.configure_file_sd(std::move(file));
                else
                    session.configure_sd({}, false);
            });
            storage_panel_->invalidate();
            storage_panel_->set_sd_filename(
                QDir::toNativeSeparators(QString::fromStdU16String(backing_path.u16string())));
            note(mode == SdAction::eject
                     ? ui("SD card ejected.")
                     : ui("SD card inserted (%1).")
                           .arg(QLocale(active_language())
                                    .formattedDataSize(qint64(size), 0,
                                                       QLocale::DataSizeIecFormat)));
            update_actions();
            refresh();
        };
        if (mode == SdAction::create) {
            const auto path = QString::fromStdU16String(backing_path.u16string());
            output->validate();
            storage_busy(true);
            storage_panel_->set_available(false);
            resume_after_storage_ = running;
            try {
                new BackgroundTask(
                    statusBar(), ui("Creating SD image"), QDir::toNativeSeparators(path),
                    [capacity, output](const auto& progress) {
                        FileSdImage::create(output->temporary, capacity, progress);
                    },
                    [this, output, attach](bool cancelled, const QString& error) {
                        QString issue = error;
                        if (!cancelled && error.isEmpty()) {
                            try {
                                output->commit();
                                attach();
                            } catch (const std::exception& e) {
                                issue = localized_error(e.what());
                            }
                        }
                        storage_busy(false);
                        if (!issue.isEmpty())
                            QMessageBox::warning(this, ui("SD card"), issue);
                    });
            } catch (...) {
                storage_busy(false);
                throw;
            }
            return;
        }
        const WaitCursor busy;
        attach();
    } catch (const std::exception& error) {
        QMessageBox::warning(this, ui("SD card"), localized_error(error.what()));
    }
    set_running(running);
}
bool CalculatorWindow::confirm_discard() {
    if (!confirm_sd_discard())
        return false;
    if (!runtime_.call([](Session& session) { return session.flash_modified(); }))
        return true;
    const auto answer = QMessageBox::warning(
        this, ui("Unsaved virtual flash"),
        ui("This calculator's virtual flash has changed. Export it before closing or replacing "
           "it?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Save)
        return save_flash();
    return answer == QMessageBox::Discard;
}

bool CalculatorWindow::save_flash() {
    const bool running = observation().running;
    set_running(false);
    const auto path = QFileDialog::getSaveFileName(this, ui("Export a new flash copy"),
                                                   file_dialog_directory(), ui("Flash (*.bin)"));
    bool ok = false;
    if (!path.isEmpty()) {
        try {
            const auto bytes = runtime_.call([](Session& session) {
                const auto& machine = session.machine();
                if (const auto nor = machine.nor_status(); nor && nor->busy)
                    throw Fault("Cannot export flash during a pending NOR operation");
                const auto image = machine.flash_image();
                return std::vector<u8>(image.begin(), image.end());
            });
            write_export(path, bytes);
            runtime_.call([](Session& session) { session.mark_flash_saved(); });
            note(ui("Exported a new virtual flash copy."));
            ok = true;
        } catch (const std::exception& e) {
            QMessageBox::critical(this, ui("Export refused"), localized_error(e.what()));
        }
    }
    if (running)
        set_running(true);
    return ok;
}

void CalculatorWindow::update_inactive_pause() {
    if ((!pause_inactive_ && !resume_on_activation_) || closing_ || script_running() ||
        import_future_ || storage_dialog_active_ || serial_connected())
        return;
    // A floating tool or a dialog belonging to this calculator is still active.
    auto* active = QApplication::activeWindow();
    while (active && active != this)
        active = active->parentWidget();
    const auto state = observation();
    if (pause_inactive_ && (!active || isMinimized())) {
        if (state.running && !state.breakpoint) {
            set_running(false);
            resume_on_activation_ = true;
        }
    } else if (resume_on_activation_) {
        resume_on_activation_ = false;
        if (state.loaded && !state.running && !state.breakpoint && state.fault.empty())
            set_running(true);
    }
}

void CalculatorWindow::autosave() {
    // The owner thread takes a consistent snapshot between execution slices.
    // Never stop the UI, borrow machine memory or write on the owner thread.
    if (autosave_job_ || closing_ || !observation().loaded || rom_identity_.sha256.empty() ||
        serial_connected() || script_running() || storage_dialog_active_ || import_future_ ||
        storage_panel_->busy() || observation().examination_mode)
        return;
    const auto path =
        QDir(personalization_root())
            .filePath(QStringLiteral("autosave/") + QString::fromStdString(rom_identity_.sha256));
    try {
        auto snapshot = runtime_.submit([](Session& session) { return session.save_snapshot(); });
        autosave_job_.emplace(std::async(std::launch::async, [path, keep = autosave_keep_,
                                                              task =
                                                                  std::move(snapshot)]() mutable {
            const auto bytes = task.get();
            QDir folder(path);
            if (!folder.mkpath(QStringLiteral(".")))
                throw Fault("Cannot create the autosave folder");
            QLockFile lock(folder.filePath(QStringLiteral(".autosave.lock")));
            if (!lock.tryLock(5000))
                throw Fault("Cannot lock the autosave folder");
            const auto name = QStringLiteral("auto-%1-%2.e98state")
                                  .arg(QDateTime::currentDateTimeUtc().toString(
                                           QStringLiteral("yyyyMMdd-HHmmss-zzz")),
                                       QUuid::createUuid().toString(QUuid::Id128));
            write_export(folder.filePath(name), bytes);
            // Prune only our files and only after the new file is committed.
            const QRegularExpression generated(
                QStringLiteral("^auto-[0-9]{8}-[0-9]{6}-[0-9]{3}-[0-9a-f]{32}\\.e98state$"));
            int retained = 1;
            for (const auto& file : folder.entryList(QDir::Files | QDir::NoSymLinks, QDir::Time)) {
                if (file != name && generated.match(file).hasMatch() && ++retained > keep &&
                    !folder.remove(file))
                    throw Fault("Cannot remove an old autosave");
            }
        }));
    } catch (const std::exception& error) {
        note(ui("Autosave failed: %1").arg(localized_error(error.what())), LogLevel::warning);
    }
}

void CalculatorWindow::save_state_file(const QString& path) {
    if (serial_connected())
        throw Fault("Disconnect the virtual cable before saving a state");
    if (observation().running)
        throw Fault(ui("Pause emulation before saving a state").toStdString());
    write_export(path, runtime_.call([](Session& session) { return session.save_snapshot(); }));
}

void CalculatorWindow::load_state_file(const QString& path) {
    if (serial_connected())
        throw Fault("Disconnect the virtual cable before restoring a state");
    if (observation().running)
        throw Fault(ui("Pause emulation before restoring a state").toStdString());
    restore_state(load_bytes(path, qint64(SnapshotCodec::max_bytes)));
}

void CalculatorWindow::restore_state(std::vector<u8> bytes) {
    runtime_.call([bytes = std::move(bytes)](Session& session) { session.load_snapshot(bytes); });
    keyboard_down_.clear();
    shift_pending_ = false;
    held_.clear();
    manual_held_.clear();
    memory_->clear();
    const auto bp =
        runtime_.call([](Session& session) { return session.machine().breakpoint_address(); });
    breakpoint_address_->setText(bp ? hex32(*bp) : QString{});
    breakpoint_condition_->clear();
    refresh();
}

void CalculatorWindow::save_state() {
    const bool running = observation().running;
    set_running(false);
    QFileDialog dialog(this, ui("Save calculator state"), file_dialog_directory());
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setNameFilter(ui("Emu98 state (*.e98state)"));
    dialog.setDefaultSuffix(QStringLiteral("e98state"));
    if (dialog.exec() == QDialog::Accepted) {
        try {
            {
                const WaitCursor busy;
                save_state_file(dialog.selectedFiles().front());
            }
            if (observation().sd_file_backed) {
                const auto message =
                    ui("State saved. Restore with the same SD contents and access mode.");
                note(message);
                storage_panel_->on_status(message);
                QMessageBox::information(this, ui("Save calculator state"), message);
            } else {
                note(ui("State saved."));
            }
        } catch (const std::exception& e) {
            QMessageBox::critical(this, ui("State save refused"), localized_error(e.what()));
        }
    }
    set_running(running);
}

void CalculatorWindow::load_state(const QString& selected) {
    const bool running = observation().running;
    set_running(false);
    const auto path =
        selected.isEmpty()
            ? QFileDialog::getOpenFileName(this, ui("Load state for the open backup"),
                                           file_dialog_directory(), ui("Emu98 state (*.e98state)"))
            : selected;
    if (path.isEmpty()) {
        set_running(running);
        return;
    }
    try {
        auto bytes = load_bytes(path, qint64(SnapshotCodec::max_bytes));
        {
            const WaitCursor busy;
            runtime_.call([&bytes](Session& session) { session.validate_snapshot(bytes); });
        }
        if (!test_mode_ &&
            (QMessageBox::question(
                 this, ui("Restore calculator state"),
                 ui("Replace the current CPU, RAM, and virtual flash with this state? "
                    "The original backup stays read-only.")) != QMessageBox::Yes ||
             !confirm_discard())) {
            set_running(running);
            return;
        }
        // Recheck against the current media, using the same host bytes that
        // passed preflight even if the file was changed during the prompt.
        const WaitCursor busy;
        restore_state(std::move(bytes));
        storage_panel_->invalidate();
        note(ui("State restored."));
        calculator_->setFocus(Qt::OtherFocusReason);
    } catch (const std::exception& e) {
        note(ui("Restore refused: %1").arg(localized_error(e.what())));
        QMessageBox::warning(this, ui("State restore refused"), localized_error(e.what()));
        set_running(running);
    }
}

void CalculatorWindow::fork_window() {
    if (serial_connected())
        return;
    const bool running = observation().running;
    set_running(false);
    try {
        auto* window =
            new CalculatorWindow(runtime_.call([](Session& session) { return session.fork(); }),
                                 source_ + ui(" (state fork)"));
        window->setAttribute(Qt::WA_DeleteOnClose);
        window->show();
        note(ui("State forked."));
    } catch (const std::exception& e) {
        QMessageBox::critical(this, ui("State fork refused"), localized_error(e.what()));
    }
    set_running(running);
}

bool CalculatorWindow::storage_drop_at(const QPoint& global) const {
    return storage_dock_ && storage_dock_->isVisible() &&
           storage_dock_->rect().contains(storage_dock_->mapFromGlobal(global));
}

void CalculatorWindow::dragEnterEvent(QDragEnterEvent* event) {
    dispatch_file_drop(*event, mapToGlobal(event->position().toPoint()), false);
}

void CalculatorWindow::dropEvent(QDropEvent* event) {
    dispatch_file_drop(*event, mapToGlobal(event->position().toPoint()), true);
}

void CalculatorWindow::dispatch_file_drop(QDropEvent& event, const QPoint& global, bool commit) {
    if (storage_drop_at(global)) {
        storage_panel_->handle_file_drop(event, global, commit);
        return;
    }
    storage_panel_->clear_file_drop_target();
    QStringList paths;
    const auto kind = classify_drop(*event.mimeData(), observation().loaded,
                                    sd_attach_action_->isEnabled(), paths);
    if (storage_dialog_active_ || import_future_ || !(event.possibleActions() & Qt::CopyAction) ||
        kind == DropKind::invalid ||
        (serial_connected() && kind != DropKind::flash && kind != DropKind::resource)) {
        if (!commit)
            static_cast<QDragMoveEvent&>(event).ignore(
                QRect(event.position().toPoint(), QSize(1, 1)));
        else
            event.ignore();
        return;
    }
    event.setDropAction(Qt::CopyAction);
    if (!commit) {
        static_cast<QDragMoveEvent&>(event).accept(QRect(event.position().toPoint(), QSize(1, 1)));
        return;
    }
    event.accept();
    switch (kind) {
    case DropKind::flash: {
        const bool running = observation().running;
        set_running(false);
        auto selected = open_rom_path(this, paths.front());
        set_running(running);
        if (selected)
            load_path(selected->path, std::move(selected->machine));
        break;
    }
    case DropKind::sd:
        change_sd(SdAction::choose, paths.front());
        break;
    case DropKind::state:
        load_state(paths.front());
        break;
    case DropKind::storage:
        import_paths(paths);
        break;
    case DropKind::resource:
        import_dropped_resources(paths);
        break;
    case DropKind::invalid:
        break;
    }
}

void CalculatorWindow::save_screen() {
    const auto screenshot = rendered().copy();
    const auto path = QFileDialog::getSaveFileName(this, ui("Save LCD screenshot"),
                                                   file_dialog_directory(), ui("PNG (*.png)"));
    if (!path.isEmpty()) {
        try {
            FileSdImage::check_export_target(std::filesystem::path(path.toStdU16String()));
        } catch (const std::exception& error) {
            QMessageBox::warning(this, ui("Export refused"), localized_error(error.what()));
            return;
        }
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || !screenshot.save(&file, "PNG") || !file.commit()) {
            QMessageBox::critical(this, ui("Export failed"), ui("Could not write PNG."));
        }
    }
}

void CalculatorWindow::update_gif_action() {
    if (!gif_action_)
        return;
    gif_action_->setText(gif_ ? ui("Stop GIF recording") : ui("Record LCD GIF…"));
    gif_action_->setIcon(menu_art(palette(), gif_ ? MenuArt::finish_film : MenuArt::film));
    gif_action_->setEnabled(gif_.has_value() || observation().loaded);
    update_activity();
}

void CalculatorWindow::toggle_gif() {
    if (gif_) {
        stop_gif();
        return;
    }
    if (!observation().loaded || storage_dialog_active_ || import_future_)
        return;
    const auto path = QFileDialog::getSaveFileName(
        this, ui("Record LCD GIF…"), file_dialog_directory(), QStringLiteral("GIF (*.gif)"));
    if (path.isEmpty())
        return;
    gif_path_ = path;
    gif_stamp_ = OutputStamp(path);
    gif_.emplace(unsigned(gif_scale_));
    gif_delay_ = u16((100 / gif_fps_) * (1 + gif_skip_));
    gif_panel_->set_path(path);
    show_recording_dock(gif_dock_);
    gif_clock_.start();
    sample_gif();
    if (gif_)
        gif_timer_.start(int(gif_delay_) * 10);
    update_gif_action();
}

void CalculatorWindow::sample_gif() {
    if (!gif_)
        return;
    const auto observed = observation();
    const auto seconds = gif_clock_.elapsed() / 1000;
    if (!observed.loaded || seconds >= 300) {
        stop_gif(seconds >= 300 ? ui("5 minute limit reached.") : QString{});
        return;
    }
    const auto palette = display_.current();
    const bool backlit =
        observed.lcd_enabled && !observed.deep_standby &&
        (observed.profile.id == fx_sh3_slim_boot.id ? observed.slim_backlight : palette.backlit);
    const auto background = backlit ? palette.backlight : palette.background;
    try {
        gif_->append(observed.lcd, palette.foreground.rgb(), background.rgb(), gif_delay_);
    } catch (const std::exception& error) {
        stop_gif(localized_error(error.what()));
        return;
    }
    gif_panel_->sample(*gif_, seconds, rendered(), gif_scale_, gif_delay_);
    const auto left = gif_->remaining_frames();
    if (!left) {
        stop_gif(gif_->frames() == LcdGif::frame_limit ? ui("Frame limit reached.")
                                                       : ui("64 MiB limit reached."));
        return;
    }
}

void CalculatorWindow::stop_gif(const QString& reason) {
    gif_timer_.stop();
    if (!gif_)
        return;
    auto recording = std::move(*gif_);
    gif_.reset();
    update_gif_action();
    auto target = gif_path_;
    for (;;) {
        try {
            if (OutputStamp(target) != gif_stamp_)
                throw Fault(ui("The file has changed. Reopen it or use Save as.").toStdString());
            write_export(target, recording.finish());
            gif_panel_->set_path(target);
            note((reason + QLatin1Char(' ') + ui("GIF saved.")).trimmed());
            break;
        } catch (const std::exception& error) {
            QMessageBox prompt(QMessageBox::Warning, ui("Export failed"),
                               target + QLatin1Char('\n') + localized_error(error.what()),
                               QMessageBox::Retry | QMessageBox::Save | QMessageBox::Discard, this);
            prompt.button(QMessageBox::Save)->setText(ui("Save as…"));
            prompt.setDefaultButton(QMessageBox::Save);
            prompt.setEscapeButton(QMessageBox::Retry);
            const auto response = prompt.exec();
            if (response == QMessageBox::Discard) {
                gif_panel_->clear();
                break;
            }
            if (response == QMessageBox::Save) {
                const auto path = QFileDialog::getSaveFileName(this, ui("Save as…"), target,
                                                               QStringLiteral("GIF (*.gif)"));
                if (!path.isEmpty()) {
                    target = path;
                    gif_stamp_ = OutputStamp(path);
                }
            }
        }
    }
    gif_path_.clear();
    gif_stamp_ = {};
}

void CalculatorWindow::browse_storage() {
    if (serial_connected() || import_future_ || storage_dialog_active_ || !observation().loaded)
        return;
    storage_dock_->show();
    storage_dock_->raise();
    storage_panel_->reload();
}

void CalculatorWindow::exit_examination_mode() {
    if (serial_connected() || storage_dialog_active_ || import_future_ || storage_panel_->busy() ||
        !observation().examination_mode)
        return;
    const auto title = ui("Exit examination mode");
    if (!test_mode_ && QMessageBox::question(this, title,
                                             ui("Ask the calculator OS to exit examination mode? "
                                                "Work done during the exam will be discarded."),
                                             QMessageBox::Yes | QMessageBox::No,
                                             QMessageBox::No) != QMessageBox::Yes)
        return;
    storage_busy(true, title);
    try {
        auto task = runtime_.submit([](Session& session) { session.exit_examination_mode(); });
        wait_for_guest(this, task, title,
                       observation().usb_mass_storage
                           ? ui("Exiting examination mode via the three-pin LINK cable…")
                           : ui("Exiting examination mode via USB Protocol 7…"));
        storage_panel_->invalidate();
        memory_->clear();
        storage_busy(false);
    } catch (const std::exception& e) {
        storage_busy(false);
        report_error(localized_error(e.what()));
    }
    refresh();
}

namespace {
QString mount_instructions(const QString& shown, bool manual, bool sd, bool readonly = false) {
    const auto path = QDir::toNativeSeparators(shown);
    if (readonly)
        return (manual ? ui("Unmount the VHD before continuing: %1")
                       : ui("Close all files on %1 before unmounting."))
            .arg(path);
    return (manual ? ui("Mount this VHD using your operating system, edit files, and safely "
                        "unmount it before applying changes: %1")
                   : ui("Edit files on the mounted drive %1. Close all files and Explorer "
                        "windows before applying changes."))
               .arg(path) +
           QStringLiteral("\n\n") +
           (sd ? ui("Do not format the disk. The calculator is paused.")
               : ui("Do not format the disk or modify @MainMem. The calculator is paused."));
}
} // namespace

void CalculatorWindow::mount_sd() {
    const auto state = observation();
    if (!sd_mount_action_->isEnabled() || !state.sd_present || state.sd_busy ||
        state.examination_mode || serial_connected() || storage_panel_->busy() || import_future_ ||
        storage_dialog_active_)
        return;
    const auto title = ui("Mount SD card to system…");
    storage_busy(true, ui("Preparing storage mount…"));
    storage_panel_->set_available(false);
    try {
        QTemporaryDir temp;
        if (!temp.isValid())
            throw Fault("Cannot create temporary directory");
        const auto path =
            std::filesystem::path(temp.filePath(QStringLiteral("SD.vhd")).toStdU16String());
        if (!storage_mount_id_)
            storage_mount_id_ = reserve_msc_mount_id();
        auto name = QFileInfo(source_).completeBaseName();
        if (name.startsWith(QStringLiteral("fx-"), Qt::CaseInsensitive))
            name.remove(0, 3);
        const auto stem = name.isEmpty() ? QStringLiteral("SD") : QStringLiteral("SD-") + name;
        const auto volume = QStringLiteral("%1 (%2)").arg(stem).arg(*storage_mount_id_);
        const auto label = msc_mount_label(stem.toStdU16String(), *storage_mount_id_);
        struct Baseline {
            u64 generation;
            std::string digest;
            SdSectorChanges labels;
        };
        auto prepare = runtime_.submit([path, label](Session& session) {
            const auto* card = session.machine().sd();
            if (!card || !card->present() || card->busy())
                throw Fault("SD card is busy");
            const auto digest = card->writable() ? card->media_digest() : std::string{};
            stage_sd_mount(*card, path);
            auto labels = sd_mount_label_changes(*card, label);
            FileSdImage::open(path, true)->apply_sector_changes(labels);
            return Baseline{session.media_generation(), digest, std::move(labels)};
        });
        const auto identity = wait_for_guest(this, prepare, title, ui("Preparing storage mount…"));
#ifdef Q_OS_WIN
        const bool manual = test_mode_;
#else
        const bool manual = true;
#endif
        const bool readonly = !state.sd_writable;
        const auto visit = [this, &volume, readonly, manual_mode = manual](const auto& location) {
            const auto shown = QString::fromStdU16String(location.u16string());
            if (!manual_mode)
                QDesktopServices::openUrl(QUrl::fromLocalFile(shown));
            QMessageBox dialog(QMessageBox::Information, volume,
                               mount_instructions(shown, manual_mode, true, readonly),
                               QMessageBox::NoButton, this);
            dialog.setProperty("staging-location", shown);
            if (readonly) {
                dialog.addButton(ui("Unmount"), QMessageBox::AcceptRole);
                dialog.exec();
                return false;
            }
            auto* apply = dialog.addButton(ui("Apply and unmount"), QMessageBox::AcceptRole);
            dialog.addButton(ui("Discard changes"), QMessageBox::RejectRole);
            for (;;) {
                dialog.exec();
                if (dialog.clickedButton() == apply)
                    return true;
                if (QMessageBox::question(
                        this, volume, ui("Discard all changes to the mounted drive?"),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
                    return false;
            }
        };
        while (visit_host_volume(path, manual, readonly, visit)) {
            try {
                auto commit = runtime_.submit([path, identity](Session& session) {
                    return session.apply_sd_mount(path, identity.generation, identity.digest,
                                                  identity.labels);
                });
                if (wait_for_guest(this, commit, title, ui("Verifying storage…"))) {
                    storage_panel_->invalidate();
                    note(ui("Storage updated."));
                }
                break;
            } catch (const std::exception& e) {
                QMessageBox retry(QMessageBox::Warning, ui("Storage mount failed"),
                                  localized_error(e.what()), QMessageBox::NoButton, this);
                auto* again = retry.addButton(ui("Edit again"), QMessageBox::AcceptRole);
                retry.addButton(ui("Discard changes"), QMessageBox::RejectRole);
                retry.exec();
                if (retry.clickedButton() != again)
                    break;
            }
        }
    } catch (const std::exception& e) {
        QMessageBox::warning(this, ui("Storage mount failed"), localized_error(e.what()));
    }
    storage_busy(false);
    refresh();
}

void CalculatorWindow::mount_storage() {
    if (observation().examination_mode || serial_connected() || import_future_ ||
        storage_dialog_active_ || !observation().loaded || storage_panel_->busy() ||
        !observation().usb_mass_storage)
        return;
    storage_busy(true, ui("Preparing storage mount…"));
    storage_panel_->set_available(false);
    const auto wait = [this](auto& task, const QString& message) {
        return wait_for_guest(this, task, ui("Mount storage to system…"), message);
    };
    try {
        auto prepare = runtime_.submit([](Session& session) {
            const auto state = sha256(session.save_snapshot());
            return std::pair{state, session.read_giii_usb_volume()};
        });
        auto [identity, original] = wait(prepare, ui("Preparing storage mount…"));
#ifdef Q_OS_WIN
        // A self-test must never attach a device to the host OS.
        const bool manual = test_mode_;
#else
        const bool manual = true;
#endif
        if (!storage_mount_id_)
            storage_mount_id_ = reserve_msc_mount_id();
        const auto rom_name = QFileInfo(source_).completeBaseName();
        const auto volume =
            QStringLiteral("%1 (%2)").arg(rom_name.isEmpty() ? ui("Virtual calculator") : rom_name,
                                          QString::number(*storage_mount_id_));
        const auto apply_or_discard = [this, &volume](QMessageBox& dialog, const QString& action) {
            auto* apply = dialog.addButton(action, QMessageBox::AcceptRole);
            dialog.addButton(ui("Discard changes"), QMessageBox::RejectRole);
            for (;;) {
                dialog.exec();
                if (dialog.clickedButton() == apply)
                    return true;
                if (QMessageBox::question(
                        this, volume, ui("Discard all changes to the mounted drive?"),
                        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
                    return false;
            }
        };
        const auto confirm_mount = [this, manual_mode = manual, &volume,
                                    &apply_or_discard](const auto& location) {
            const auto shown = QString::fromStdU16String(location.u16string());
            if (!manual_mode)
                QDesktopServices::openUrl(QUrl::fromLocalFile(shown));
            QMessageBox dialog(QMessageBox::Information, volume,
                               mount_instructions(shown, manual_mode, false), QMessageBox::NoButton,
                               this);
            if (manual_mode)
                dialog.setProperty("staging-location", shown);
            return apply_or_discard(dialog, ui("Apply and unmount"));
        };
        // The staging VHD remains available until the transaction succeeds
        // or the user explicitly discards it. A retry never changes the
        // original guest snapshot or the baseline for conflict detection.
        MscMountReview review;
        review.apply = [&](const std::vector<u8>& edited) {
            auto commit = runtime_.submit([expected_state = identity, expected_disk = original,
                                           disk = edited](Session& session) {
                if (sha256(session.save_snapshot()) != expected_state)
                    throw Fault("Calculator state changed during the storage mount");
                return session.edit_giii_usb_volume([&](std::span<const u8> before) {
                    if (!std::ranges::equal(before, expected_disk))
                        throw Fault("Calculator storage changed during the storage mount");
                    return disk;
                });
            });
            (void)wait(commit, ui("Verifying storage…"));
        };
        review.retry = [&](const std::exception& error) {
            QMessageBox retry(QMessageBox::Warning, ui("Storage mount failed"),
                              localized_error(error.what()), QMessageBox::NoButton, this);
            retry.setObjectName(QStringLiteral("msc-retry"));
            return apply_or_discard(retry, ui("Edit again"));
        };
        const auto edited =
            edit_host_msc_disk({}, original, manual, confirm_mount, rom_name.toStdU16String(),
                               *storage_mount_id_, review);
        const bool updated = edited && *edited != original;
        if (updated)
            storage_panel_->invalidate();
        storage_busy(false);
        if (updated)
            note(ui("Storage updated."));
    } catch (const std::exception& e) {
        storage_busy(false);
        QMessageBox::warning(this, ui("Storage mount failed"), localized_error(e.what()));
    }
    refresh();
}

void CalculatorWindow::storage_busy(bool busy, const QString& message) {
    if (busy) {
        storage_notice_.stop();
        statusBar()->setToolTip({});
        resume_after_storage_ = observation().running;
        set_running(false);
        storage_dialog_active_ = true;
        set_busy(true);
        statusBar()->showMessage(message);
    } else {
        storage_dialog_active_ = false;
        set_busy(false);
        set_running(resume_after_storage_);
    }
}

void CalculatorWindow::import_files(std::string directory, std::optional<bool> main_memory) {
    if (serial_connected())
        return;
    const bool running = observation().running;
    set_running(false);
    const auto paths = QFileDialog::getOpenFileNames(
        this, ui("Import native calculator files"), file_dialog_directory(),
        main_memory.value_or(false)
            ? QStringLiteral("G1M / G2M (*.g1m *.G1M *.g1r *.G1R *.g2m *.G2M *.g2r *.G2R)")
            : ui("All files (*)"));
    set_running(running);
    if (!paths.isEmpty())
        import_paths(paths, std::move(directory), main_memory);
}

void CalculatorWindow::import_paths(const QStringList& paths, std::string directory,
                                    std::optional<bool> requested_main) {
    if (serial_connected())
        return;
    const bool running = observation().running;
    set_running(false);
    const auto target =
        directory.empty() ? ui("Storage memory") : QString::fromStdString(directory);
    try {
        std::vector<StorageFile> files;
        files.reserve(std::size_t(paths.size()));
        const auto limit =
            observation().usb_mass_storage ? Session::export_byte_limit : native_storage_capacity;
        for (const auto& path : paths) {
            auto bytes =
                load_bytes(path, is_main_archive(path) ? std::numeric_limits<u32>::max() : limit);
            files.push_back({QFileInfo(path).fileName().toStdString(), std::move(bytes)});
        }
        QDialog preview(this);
        preview.setWindowTitle(ui("Import files"));
        preview.setObjectName(QStringLiteral("import-preview"));
        preview.resize(520, 340);
        auto* layout = new QVBoxLayout(&preview);
        const auto heading_text = ui("Import into %1").arg(target);
        const bool offer_main =
            directory.empty() &&
            (observation().profile.id == gii_sh4a.id ||
             observation().profile.id == giii_sh4a_research.id) &&
            rom_identity_.board != BoardVariant::fd10_pro &&
            std::ranges::all_of(paths, [](const auto& path) { return is_main_archive(path); });
        if (requested_main.value_or(false) && !offer_main)
            throw Fault("Select G1M or G2M archives for main memory.");
        QComboBox* destination = nullptr;
        if (offer_main) {
            destination = new QComboBox(&preview);
            destination->setObjectName(QStringLiteral("import-destination"));
            destination->addItem(heading_text);
            destination->addItem(ui("Import into %1").arg(ui("Main memory")));
            // A drop on the calculator has no explicit volume. A drop on the
            // storage root has an empty path too, but explicitly targets flash.
            destination->setCurrentIndex(requested_main.value_or(true) ? 1 : 0);
            layout->addWidget(destination);
        } else {
            auto* heading = new QLabel(heading_text, &preview);
            heading->setTextFormat(Qt::PlainText);
            layout->addWidget(heading);
        }
        auto* list = new QListWidget(&preview);
        list->setSelectionMode(QAbstractItemView::NoSelection);
        list->setSpacing(5);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        std::set<std::pair<std::string, std::string>> names;
        std::vector<StorageFile> current;
        if (offer_main) {
            current = runtime_.call(
                [](Session& session) { return session.machine().main_memory_files(); });
            names.emplace("$GLOBAL", "SETUP");
            names.emplace("$GLOBAL", "ALPHAMEM");
            for (const auto& file : current)
                if (editable_g1m_file(file))
                    for (const auto& record : inspect_g1m_records(file.data))
                        names.emplace(record.folder, record.name);
        }
        for (const auto& file : files) {
            const auto filename = QString::fromStdString(file.name);
            auto* item = new QListWidgetItem(list);
            auto* row = new QWidget(list);
            auto* line = new QHBoxLayout(row);
            line->setContentsMargins(8, 8, 8, 8);
            auto* artwork = new QLabel(row);
            artwork->setFixedSize(66, 42);
            artwork->setAlignment(Qt::AlignCenter);
            artwork->setPixmap(style()->standardIcon(QStyle::SP_FileIcon).pixmap(32, 32));
            line->addWidget(artwork);
            auto* info = new QVBoxLayout;
            auto* title_row = new QHBoxLayout;
            auto* name = new QLabel(filename, row);
            name->setTextFormat(Qt::PlainText);
            name->setWordWrap(true);
            auto font = name->font();
            font.setBold(true);
            name->setFont(font);
            title_row->addWidget(name, 1);
            title_row->addWidget(new QLabel(display_size(file.data.size()), row));
            info->addLayout(title_row);
            if (filename.endsWith(QStringLiteral(".g1a"), Qt::CaseInsensitive)) {
                const auto metadata = inspect_g1a(file.data);
                QImage bitmap(30, 17, QImage::Format_RGB32);
                for (int y = 0; y < 17; ++y)
                    for (int x = 0; x < 30; ++x)
                        bitmap.setPixel(x, y,
                                        metadata.icon[std::size_t(y * 4 + x / 8)] &
                                                (0x80u >> unsigned(x % 8))
                                            ? qRgb(20, 30, 24)
                                            : qRgb(226, 234, 216));
                artwork->setPixmap(QPixmap::fromImage(
                    bitmap.scaled(60, 34, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
                auto* details = new QFormLayout;
                details->setContentsMargins(0, 0, 0, 0);
                details->setVerticalSpacing(2);
                const auto field = [&](const QString& label, const std::string& content) {
                    auto* value = new QLabel(QString::fromStdString(content), row);
                    value->setTextFormat(Qt::PlainText);
                    value->setWordWrap(true);
                    details->addRow(label, value);
                };
                field(ui("Add-in name"), metadata.name);
                field(ui("Version"), metadata.version);
                field(ui("Internal name"), metadata.internal_name);
                field(ui("Build date"), metadata.date);
                info->addLayout(details);
            } else if (is_main_archive(filename)) {

                line->setAlignment(artwork, Qt::AlignTop);
                try {
                    const auto records = inspect_g1m_records(file.data);
                    artwork->setObjectName(QStringLiteral("g1m-program-icon"));
                    QStringList categories;
                    std::map<QString, int> counts;
                    for (const auto& record : records)
                        ++counts[g1m_category(record)];
                    for (const auto& [category, number] : counts)
                        categories << (category == QStringLiteral("PROGRAM")
                                           ? ui("BASIC programs: %1").arg(number)
                                           : category + QStringLiteral(" × %1").arg(number));
                    auto* count = new QLabel(categories.join(QStringLiteral("   ")), row);
                    count->setObjectName(QStringLiteral("g1m-program-count"));
                    count->setTextFormat(Qt::PlainText);
                    count->setWordWrap(true);
                    info->addWidget(count);
                    auto* details = new QGridLayout;
                    details->setColumnStretch(0, 1);
                    details->setVerticalSpacing(2);
                    int index = 0;
                    for (const auto& record : records) {
                        auto* label = new QLabel(g1m_label(record), row);
                        label->setTextFormat(Qt::PlainText);
                        details->addWidget(label, index, 0);
                        if (offer_main && !names.emplace(record.folder, record.name).second) {
                            auto* warning = new QLabel(ui("Name conflict"), row);
                            details->addWidget(warning, index, 1);
                            warning->setVisible(destination->currentIndex() == 1);
                            connect(destination, &QComboBox::currentIndexChanged, warning,
                                    [warning](int target_index) {
                                        warning->setVisible(target_index == 1);
                                    });
                        }
                        details->addWidget(new QLabel(display_size(record.size), row), index, 2,
                                           Qt::AlignRight);
                        ++index;
                    }
                    info->addLayout(details);
                } catch (const Fault& error) {
                    // The untouched archive is still valid as an ordinary storage file.
                    if (destination) {
                        destination->setCurrentIndex(0);
                        if (auto* model = qobject_cast<QStandardItemModel*>(destination->model()))
                            model->item(1)->setEnabled(false);
                    }
                    auto* warning = new QLabel(localized_error(error.what()), row);
                    warning->setTextFormat(Qt::PlainText);
                    warning->setWordWrap(true);
                    info->addWidget(warning);
                }
            }
            line->addLayout(info, 1);
            item->setSizeHint(row->sizeHint());
            list->setItemWidget(item, row);
        }
        layout->addWidget(list, 1);
        auto* explanation = new QLabel(ui("The calculator may switch to LINK."), &preview);
        explanation->setWordWrap(true);
        layout->addWidget(explanation);
        auto* buttons =
            new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &preview);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &preview, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &preview, &QDialog::reject);
        if (preview.exec() != QDialog::Accepted) {
            set_running(running);
            return;
        }
        const bool main_memory = destination && destination->currentIndex() == 1;
        std::optional<ImportPlan> plan;
        if (main_memory) {
            plan = prepare_main_import(*this, std::move(files), paths, current);
        } else {
            auto catalog = storage_panel_->cached_storage_entries();
            if (!catalog) {
                auto task = runtime_.submit(
                    [](Session& session) { return session.storage_catalog().entries; });
                catalog =
                    wait_for_guest(this, task, ui("Import files"), ui("Reading storage…"), true);
            }
            plan = prepare_storage_import(*this, std::move(files), paths,
                                          observation().usb_mass_storage, directory, *catalog);
        }
        if (!plan || plan->files.empty()) {
            set_running(running);
            return;
        }
        files = std::move(plan->files);
        note(ui("Starting native USB import."), LogLevel::debug);
        resume_after_import_ = running;
        import_total_ = int(plan->items);
        import_progress_count_ = std::make_shared<std::atomic<std::size_t>>(0);
        import_cancel_ = std::make_shared<std::atomic_bool>(false);
        import_future_.emplace(runtime_.submit(
            [main_memory, replace = std::move(plan->replace), files = std::move(files),
             directory = std::move(directory), count = import_progress_count_,
             flag = import_cancel_](Session& session) {
                const auto cancelled = [flag] { return flag->load(); };
                const auto progress = [count](std::size_t n) { count->store(n); };
                if (main_memory)
                    session.import_main_programs(files, progress,
                                                 replace.empty() ? ProgramConflict::reject
                                                                 : ProgramConflict::replace,
                                                 cancelled);
                else
                    session.import_storage(files, directory, progress, replace, cancelled);
            }));
        set_busy(true);
        import_progress_ = new QProgressDialog(ui("Importing %1 / %2").arg(0).arg(import_total_),
                                               QString{}, 0, import_total_ + 1, this);
        import_progress_->setCancelButton(nullptr);
        import_progress_->setObjectName(QStringLiteral("storage-import-progress"));
        import_progress_->setWindowTitle(ui("Import"));
        import_progress_->setWindowModality(Qt::WindowModal);
        import_progress_->setWindowFlag(Qt::WindowCloseButtonHint, true);
        connect(import_progress_, &QProgressDialog::canceled, this, [this, flag = import_cancel_] {
            flag->store(true);
            statusBar()->showMessage(ui("Cancelling storage operation…"));
        });
        import_progress_->setMinimumDuration(0);
        import_progress_->setAutoClose(false);
        import_progress_->setAutoReset(false);
        import_progress_->setValue(0);
        import_progress_->show();
    } catch (const GuestReadCancelled&) {
        set_running(running);
    } catch (const std::exception& e) {
        note(ui("Import refused; existing session preserved: %1").arg(localized_error(e.what())),
             LogLevel::warning);
        QMessageBox::critical(this, ui("Import refused"), localized_error(e.what()));
        set_running(running);
    }
}

void CalculatorWindow::set_busy(bool busy) {
    menuBar()->setEnabled(!busy);
    centralWidget()->setEnabled(!busy);
    for (auto* toolbar : findChildren<QToolBar*>())
        toolbar->setEnabled(!busy);
    for (auto* dock : {registers_dock_, memory_dock_, disassembly_dock_, log_dock_, lcd_dock_})
        dock->setEnabled(!busy);
    if (debug_workspace_)
        debug_workspace_->set_busy(busy);
    for (auto* dock : {breakpoints_dock_, watchpoints_dock_})
        dock->setEnabled(!busy);
    if (storage_panel_)
        storage_panel_->set_available(!busy || storage_dialog_active_);
    if (busy && import_future_)
        statusBar()->showMessage(ui("Importing…"));
    else if (!busy) {
        statusBar()->clearMessage();
        update_actions();
    }
}

void CalculatorWindow::finish_import() {
    if (import_progress_) {
        const int count = int(import_progress_count_->load());
        const auto message = count >= import_total_
                                 ? ui("Verifying imported files…")
                                 : ui("Importing %1 / %2").arg(count).arg(import_total_);
        statusBar()->showMessage(message);
        import_progress_->setLabelText(message);
        if (auto* bar = import_progress_->findChild<QProgressBar*>(); bar && bar->maximum())
            bar->setValue(count);
    }
    if (import_future_->wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;
    auto result = std::move(*import_future_);
    import_future_.reset();
    if (import_progress_) {
        import_progress_->hide();
        import_progress_->deleteLater();
        import_progress_ = nullptr;
    }
    import_progress_count_.reset();
    const bool cancelled = import_cancel_ && import_cancel_->load();
    import_cancel_.reset();
    set_busy(false);
    try {
        result.get();
        memory_->clear();
        note(ui("Files imported."));
        set_running(resume_after_import_);
        storage_panel_->request_refresh();
    } catch (const std::exception& e) {
        const std::string_view reason(e.what());
        if (cancelled && (reason == "Storage operation cancelled" ||
                          reason == "SD edit cancelled" || reason == "SD export cancelled")) {
            note(ui("Storage operation cancelled"));
            set_running(resume_after_import_);
            return;
        }
        note(ui("Import refused: %1").arg(localized_error(e.what())), LogLevel::warning);
        QMessageBox::critical(this, ui("Import refused"), localized_error(e.what()));
        set_running(resume_after_import_);
    }
}

namespace {
class BatteryCurve final : public QWidget {
  public:
    explicit BatteryCurve(QWidget* parent) : QWidget(parent) {
        setObjectName(QStringLiteral("battery-curve"));
        setAccessibleName(ui("Discharge curve"));
        setMinimumSize(365, 9 * fontMetrics().height());
    }
    void show_pack(Battery value) {
        pack_ = value;
        update();
    }

  private:
    Battery pack_;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const QLocale locale(active_language());
        const int h = fontMetrics().height(),
                  w = fontMetrics().horizontalAdvance(QStringLiteral("1.6 V  "));
        const QRectF plot(w, h, width() - w - 2 * h, height() - 3 * h);
        const auto ink = palette().color(QPalette::Text);
        const auto grid = palette().color(QPalette::Mid);
        const auto line = palette().color(QPalette::Highlight);
        p.fillRect(rect(), palette().base());
        const auto y = [&](int mv) { return plot.bottom() - (mv - 800) * plot.height() / 800; };
        for (int mv = 800; mv <= 1600; mv += 200) {
            p.setPen(grid);
            p.drawLine(QPointF(plot.left(), y(mv)), QPointF(plot.right(), y(mv)));
            p.setPen(ink);
            p.drawText(QRectF(0, y(mv) - h / 2.0, w - 6, h), Qt::AlignRight | Qt::AlignVCenter,
                       locale.toString(mv / 1000.0, 'f', 1) + QStringLiteral(" V"));
        }
        const double hours = double(pack_.capacity_mah) / pack_.load_ma;
        for (int i = 0; i <= 4; ++i) {
            const double x = plot.left() + plot.width() * i / 4;
            p.setPen(grid);
            p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            p.setPen(ink);
            const auto label = locale.toString(hours * i / 4, 'g', 3) + QStringLiteral(" h");
            const auto span = fontMetrics().horizontalAdvance(label) + 2;
            p.drawText(QRectF(std::min(x - span / 2.0, double(width() - span - 3)),
                              plot.bottom() + h / 2.0, span, h),
                       Qt::AlignCenter, label);
        }
        const auto point = [&](Battery sample) {
            return QPointF(plot.right() - plot.width() * sample.charge_ppm / 1000000,
                           y(sample.millivolts()));
        };
        QPolygonF curve;
        auto sample = pack_;
        for (u32 i = 0; i <= 200; ++i) {
            sample.charge_ppm = 1000000 - 5000 * i;
            curve << point(sample);
        }
        p.setRenderHint(QPainter::Antialiasing);
        const auto current = point(pack_);
        p.setPen(QPen(line, 1, Qt::DashLine));
        p.drawLine(current, QPointF(current.x(), plot.bottom()));
        p.setPen(QPen(line, 2));
        p.drawPolyline(curve);
        p.setBrush(line);
        p.setPen(QPen(palette().base(), 1.5));
        p.drawEllipse(current, 5, 5);
    }
};
} // namespace

std::function<void()> CalculatorWindow::battery_fields(QWidget* panel, QFormLayout* form) {
    const auto profile = observation().profile;
    const auto [pack, code] = runtime_.call([](Session& s) {
        auto& m = s.machine();
        return std::pair(m.battery(), m.adc_input(m.profile.battery_channel));
    });

    auto* kind = new QComboBox(panel);
    kind->setObjectName(QStringLiteral("battery-type"));
    constexpr int raw_input = 3;
    kind->addItems({ui("Off (always full)"), ui("Alkaline"), ui("Nickel-metal hydride (NiMH)"),
                    ui("Manual ADC input")});
    kind->setCurrentIndex(pack.kind == Battery::manual && code != profile.battery_adc ? raw_input
                                                                                      : pack.kind);
    form->addRow(ui("Battery type"), kind);
    auto* curve = new BatteryCurve(panel);
    form->addRow(curve);
    const auto field = [&](const QString& label, const QString& name, int low, int high, int value,
                           const QString& suffix) {
        auto* box = new QSpinBox(panel);
        box->setObjectName(name);
        box->setRange(low, high);
        box->setValue(value);
        box->setSuffix(suffix);
        form->addRow(label, box);
        return box;
    };
    const int percent = int((pack.charge_ppm + 5000) / 10000);
    auto* charge = field(ui("Remaining charge"), QStringLiteral("battery-charge"), 0, 100, percent,
                         QStringLiteral(" %"));
    auto* capacity = field(ui("Rated capacity"), QStringLiteral("battery-capacity"), 1, 10000,
                           pack.capacity_mah, QStringLiteral(" mAh"));
    auto* load = field(ui("Average current"), QStringLiteral("battery-load"), 1, 1000, pack.load_ma,
                       QStringLiteral(" mA"));
    auto* voltage = new QLabel(panel);
    form->addRow(ui("Voltage per cell"), voltage);
    auto* input = field(ui("ADC channel %1").arg(profile.battery_channel),
                        QStringLiteral("battery-adc"), 0, 1023, code, {});
    curve->setToolTip(ui("Discharge follows emulated time. Voltage is an estimate. The "
                         "OS checks the battery and may switch off at low voltage."));
    const auto settings = [=] {
        const int index = kind->currentIndex();
        if (index == raw_input || index == 0)
            return Battery{};
        return Battery{u8(index),
                       charge->value() == percent ? pack.charge_ppm : u32(charge->value()) * 10000u,
                       u16(capacity->value()), u16(load->value())};
    };
    const auto update_curve = [=] {
        const auto next = settings();
        if (next.kind == Battery::manual)
            return;
        curve->show_pack(next);
        voltage->setText(QLocale(active_language()).toString(next.millivolts() / 1000.0, 'f', 3) +
                         QStringLiteral(" V"));
        input->setValue(next.adc_code(profile.battery_adc));
    };
    const auto update_form = [=] {
        const bool automatic = settings().kind != Battery::manual;
        form->setRowVisible(curve, automatic);
        for (auto* f : {charge, capacity, load})
            form->setRowVisible(f, automatic);
        form->setRowVisible(voltage, automatic);

        form->setRowVisible(input, kind->currentIndex() != 0);
        input->setReadOnly(automatic);
        update_curve();
        if (panel->isWindow())
            panel->adjustSize();
    };
    connect(kind, &QComboBox::currentIndexChanged, panel, [=](int index) {
        if (index == Battery::alkaline || index == Battery::nimh)
            capacity->setValue(index == pack.kind       ? int(pack.capacity_mah)
                               : index == Battery::nimh ? 800
                                                        : 1200);
        else
            input->setValue(index == 0 ? profile.battery_adc : code);
        update_form();
    });
    for (auto* field_box : {charge, capacity, load})
        connect(field_box, &QSpinBox::valueChanged, panel, update_curve);
    update_form();
    return [this, settings, input, pack, code] {
        if (!battery_action_->isEnabled())
            return;
        const auto next = settings();
        if (next != pack || input->value() != code)
            runtime_.call([next, raw = u16(input->value())](Session& s) {
                auto& m = s.machine();
                if (next.kind == Battery::manual)
                    m.set_adc_input(m.profile.battery_channel, raw);
                else
                    m.set_battery(next);
            });
        refresh();
    };
}
void CalculatorWindow::edit_battery() {
    if (!battery_action_->isEnabled())
        return;
    try {
        QDialog dialog(this);
        dialog.setWindowTitle(ui("Battery") + QStringLiteral(" - Emu98"));
        auto* form = new QFormLayout(&dialog);
        const auto apply = battery_fields(&dialog, form);
        auto* buttons =
            new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        form->addRow(buttons);
        if (dialog.exec() == QDialog::Accepted)
            apply();
    } catch (const std::exception& error) {
        QMessageBox::warning(this, ui("Battery"), localized_error(error.what()));
    }
}

void CalculatorWindow::restart() {
    if (serial_connected())
        return;
    const bool running = observation().running;
    set_running(false);
    if (!test_mode_ &&
        QMessageBox::question(this, ui("Reset"),
                              ui("Keep virtual flash, discard volatile RAM, and restart?")) !=
            QMessageBox::Yes) {
        set_running(running);
        return;
    }
    try {
        runtime_.call([](Session& session) { session.restart(); });
        memory_->clear();
        breakpoint_address_->clear();
        breakpoint_condition_->clear();
        storage_panel_->invalidate();
        note(ui("Cold restart completed."));
        set_running(running);
    } catch (const std::exception& e) {
        report_error(localized_error(e.what()));
    }
}

void CalculatorWindow::new_window(bool duplicate) {
    try {
        std::unique_ptr<Machine> image;
        if (duplicate)
            image = runtime_.call([](Session& session) {
                const auto& m = session.machine();
                if (m.profile.id == giii_sh4a_research.id) {
                    if (const auto nor = m.nor_status(); nor && nor->busy)
                        throw Fault("Cannot duplicate flash during a pending NOR operation");
                    return Machine::open_giii_research(m.flash_image(), {},
                                                       m.profile.port_q_inputs);
                }
                return Machine::open_image(m.flash_image(), false, std::nullopt, m.profile.id);
            });
        auto* window =
            new CalculatorWindow(std::move(image), duplicate ? source_ + ui(" (copy)") : QString{});
        window->setAttribute(Qt::WA_DeleteOnClose);
        window->show();
        if (duplicate)
            window->set_running(true);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, ui("New window refused"), localized_error(e.what()));
    }
}

void CalculatorWindow::restore_preferences() {
    const AppSettings settings;
    pause_inactive_ = settings.value("window/pause-inactive", false).toBool();
    autosave_keep_ = std::clamp(settings.value("autosave/keep", 5).toInt(), 1, 999);
    if (settings.value("autosave/enabled", false).toBool())
        autosave_timer_.start(60000 *
                              std::clamp(settings.value("autosave/minutes", 5).toInt(), 1, 1440));
    show_breakpoint_ = settings.value("debug/reveal-breakpoint", false).toBool();
    debug_refresh_ms_ = std::clamp(settings.value("debug/refresh-ms", 250).toInt(), 50, 5000);
    debug_workspace_->set_refresh_interval(debug_refresh_ms_);
    gif_skip_ = std::clamp(settings.value("recording/skip", 0).toInt(), 0, 9);
    automatic_skin_ = settings.value(QStringLiteral("window/auto-skin"), true).toBool();
    const auto saved_skin = settings.value(QStringLiteral("window/skin")).toString();
    // Upgrade the former default grid once; preserve explicitly chosen custom skins.
    const bool legacy_default = saved_skin == QString::fromLatin1(graphite_skin_path) ||
                                saved_skin == QString::fromLatin1(light_skin_path);
    if (!saved_skin.isEmpty() && !legacy_default) {
        try {
            install_skin(saved_skin);
        } catch (const std::exception& error) {
            note(ui("Skin ignored: %1").arg(localized_error(error.what())));
        }
    }
    // Restore docks while the hidden window is still in normal state. Qt 6.8
    // defers a second layout copy when restoring a maximized/fullscreen hidden
    // window; immediate dock edits can then resurrect freed layout items.
    split_layout_needs_sizing_ =
        !restoreState(settings.value(QStringLiteral("window/layout")).toByteArray(), 1);
    // Migrate the previous stock top/bottom arrangement only. Other custom
    // placements, including independently floating docks, are left alone.
    if (!lcd_dock_->isFloating() && !keypad_dock_->isFloating() &&
        dockWidgetArea(lcd_dock_) == Qt::TopDockWidgetArea &&
        dockWidgetArea(keypad_dock_) == Qt::BottomDockWidgetArea) {
        addDockWidget(Qt::LeftDockWidgetArea, lcd_dock_);
        splitDockWidget(lcd_dock_, keypad_dock_, Qt::Vertical);
        split_layout_needs_sizing_ = true;
    }
    follow_pc_->setChecked(settings.value("window/follow-pc", true).toBool());
    const auto index =
        speed_->findData(settings.value(QStringLiteral("window/speed"), 100).toInt());
    if (index >= 0)
        speed_->setCurrentIndex(index);
    auto display = load_display_preferences();
    display.skin_foreground = display_.skin_foreground;
    display.skin_background = display_.skin_background;
    display_ = std::move(display);
    apply_lcd_palette();
    auto_accelerate_link_ =
        settings.value(QStringLiteral("serial/auto-accelerate"), false).toBool();
    storage_size_style_ =
        std::clamp(settings.value(QStringLiteral("storage/size-style"), 0).toInt(), 0, 2);
    filename_encoding_ =
        std::clamp(settings.value(QStringLiteral("storage/filename-encoding"), 0).toInt(), 0,
                   int(std::size(filename_codecs)) - 1);
    storage_panel_->set_display_options(storage_size_style_, filename_encoding_);
    gif_fps_ = settings.value(QStringLiteral("recording/fps"), 10).toInt();
    if (gif_fps_ != 5 && gif_fps_ != 10 && gif_fps_ != 20 && gif_fps_ != 25)
        gif_fps_ = 10;
    gif_scale_ = std::clamp(settings.value(QStringLiteral("recording/scale"), 1).toInt(), 1, 4);
    lock_script_keys_ = settings.value(QStringLiteral("script/lock-input"), true).toBool();
    log_level_ = LogLevel(std::clamp(settings.value(QStringLiteral("log/level"), 1).toInt(), 0, 3));
    rebuild_log();
    for (std::size_t i = 0; i < rotations_.size(); ++i) {
        const int degrees = settings.value(QStringLiteral("window/rotation-%1").arg(i), 0).toInt();
        rotations_[i] = degrees >= 0 && degrees < 360 && degrees % 90 == 0 ? degrees : 0;
    }
    set_split_display(settings.value(QStringLiteral("window/split-lcd"), false).toBool(), true);
    if (!settings.contains(QStringLiteral("window/layout")))
        developer_layout();
    restoreGeometry(settings.value(QStringLiteral("window/geometry")).toByteArray());
    apply_status_order(
        settings.value(QStringLiteral("status/order"), status_order_).toStringList());
    show_serial_status_ = settings.value("status/status-serial", true).toBool();
    for (const auto& id : status_order_) {
        auto* label = findChild<QLabel*>(id);
        if (!label || label == serial_status_)
            continue;
        const bool default_visible = label == model_status_ || label == profile_status_ ||
                                     label == speed_status_ || label == battery_status_;
        label->setVisible(
            settings.value(QStringLiteral("status/") + label->objectName(), default_visible)
                .toBool());
    }
}

void CalculatorWindow::store_preferences() {
    if (test_mode_)
        return;
    AppSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/layout"), saveState(1));
    settings.setValue(QStringLiteral("window/speed"), speed_->currentData());
    settings.setValue(QStringLiteral("serial/auto-accelerate"), auto_accelerate_link_);
    save_display_preferences(display_, false);
    settings.setValue(QStringLiteral("window/skin"), skin_path_);
    settings.setValue(QStringLiteral("window/auto-skin"), automatic_skin_);
    settings.setValue(QStringLiteral("window/skin-revision"), 3);
    settings.setValue(QStringLiteral("window/split-lcd"), split_display_);
    for (std::size_t i = 0; i < rotations_.size(); ++i)
        settings.setValue(QStringLiteral("window/rotation-%1").arg(i), rotations_[i]);
    settings.setValue(QStringLiteral("status/order"), status_order_);
    if (observation().loaded && QFileInfo(source_).isFile())
        settings.setValue(QStringLiteral("startup/last-rom"),
                          QFileInfo(source_).absoluteFilePath());
    for (const auto& id : status_order_) {
        if (auto* label = findChild<QLabel*>(id))
            settings.setValue(QStringLiteral("status/") + id,
                              label == serial_status_ ? show_serial_status_ : !label->isHidden());
    }
}

void CalculatorWindow::closeEvent(QCloseEvent* event) {
    if (import_future_ && import_cancel_) {
        import_cancel_->store(true);
        statusBar()->showMessage(ui("Cancelling storage operation…"));
    }
    if (import_future_ || storage_dialog_active_ || findChild<QWidget*>("background-task")) {
        event->ignore();
        return;
    }
    const bool running = observation().running;
    set_running(false);
    if (!close_program_editor()) {
        event->ignore();
        set_running(running);
        return;
    }
    if ((!test_mode_ && !confirm_discard()) || !finish_recording(true)) {
        event->ignore();
        set_running(running);
        return;
    }
    closing_ = true;
    stop_gif();
    disconnect_serial();
    store_preferences();
    event->accept();
}
} // namespace emu98::desktop
