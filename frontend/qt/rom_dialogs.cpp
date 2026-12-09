#include "rom_dialogs.hpp"
#include "host_usb_rom.hpp"
#include "localization.hpp"
#include "emu98/rom_capture.hpp"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <array>
#include <future>

namespace emu98::desktop {
std::vector<u8> load_bytes(const QString& path, qint64 maximum, bool exact) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() <= 0 || file.size() > maximum ||
        (exact && file.size() != maximum))
        throw Fault(ui("Invalid or unreadable input file").toStdString());
    const auto size = file.size();
    const auto bytes = file.read(size);
    if (bytes.size() != size || !file.atEnd())
        throw Fault(ui("Input file changed or could not be read completely").toStdString());
    const auto* start = reinterpret_cast<const u8*>(bytes.constData());
    return {start, start + bytes.size()};
}

void write_new(const QString& path, std::span<const u8> bytes) {
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        throw Fault(
            ui("Cannot create output (existing files are never overwritten)").toStdString());
    if (file.write(reinterpret_cast<const char*>(bytes.data()), qint64(bytes.size())) !=
            qint64(bytes.size()) ||
        !file.flush()) {
        file.close();
        file.remove();
        throw Fault(ui("Output write failed").toStdString());
    }
}

QString identity_summary(const RomIdentity& identity) {
    if (identity.exact_reference)
        return ui("Verified reference image");
    if (identity.reference_bootcode && identity.reference_os)
        return ui("Verified bootcode and OS; other flash data differs from the reference.");
    if (identity.known_firmware())
        return ui("Verified bootcode and OS version.");
    return ui("Candidate image; compatibility not verified");
}

namespace {
QString from_view(std::string_view text) {
    return QString::fromUtf8(text.data(), qsizetype(text.size()));
}

QVBoxLayout* dialog_layout(QDialog& dialog, int width) {
    dialog.setMinimumWidth(width);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(24, 24, 24, 20);
    layout->setSpacing(14);
    return layout;
}

QLabel* label(QWidget* parent, const QString& text = {}) {
    auto* result = new QLabel(text, parent);
    result->setTextFormat(Qt::PlainText);
    result->setWordWrap(true);
    return result;
}

QLabel* heading(QWidget* parent, const QString& text, int points = 18) {
    auto* result = label(parent, text);
    auto font = result->font();
    font.setPointSize(points);
    font.setBold(true);
    result->setFont(font);
    return result;
}

QFrame* separator(QWidget* parent) {
    auto* line = new QFrame(parent);
    line->setFrameShape(QFrame::NoFrame);
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background: palette(mid);"));
    return line;
}

QPushButton* button(QWidget* parent, const QString& text) {
    auto* result = new QPushButton(text, parent);
    result->setMinimumHeight(30);
    result->setAutoDefault(false);
    return result;
}

QFrame* panel(QWidget* parent) {
    auto* frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("dialog-panel"));
    frame->setStyleSheet(QStringLiteral("QFrame#dialog-panel { border: 1px solid palette(mid); "
                                        "border-radius: 8px; background: palette(base); }"));
    return frame;
}

class RomDetails final : public QWidget {
  public:
    explicit RomDetails(QWidget* parent) : QWidget(parent) {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(12);
        auto* card = panel(this);
        auto* grid = new QGridLayout(card);
        grid->setContentsMargins(16, 14, 16, 14);
        grid->setHorizontalSpacing(24);
        grid->setVerticalSpacing(10);
        const auto field = [&](int row, int column, const QString& title, const char* name) {
            auto* key = label(card, title);
            auto* value = heading(card, QString{}, 13);
            value->setObjectName(QString::fromLatin1(name));
            value->setTextInteractionFlags(Qt::TextSelectableByMouse);
            grid->addWidget(key, row, column);
            grid->addWidget(value, row + 1, column);
            return value;
        };
        profile_ = field(0, 0, ui("Machine profile"), "rom-profile");
        firmware_ = field(0, 1, ui("Firmware"), "rom-firmware");
        cpu_ = field(2, 0, ui("Processor"), "rom-processor");
        boot_ = field(2, 1, QStringLiteral("Bootcode"), "rom-bootcode");
        grid->setColumnStretch(0, 1);
        grid->setColumnStretch(1, 1);
        layout->addWidget(card);
        auto* toggle = new QToolButton(this);
        toggle->setObjectName(QStringLiteral("rom-checksums"));
        toggle->setText(ui("Checksums"));
        toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        toggle->setArrowType(Qt::RightArrow);
        toggle->setAutoRaise(true);
        toggle->setCheckable(true);
        layout->addWidget(toggle, 0, Qt::AlignLeft);
        auto* hashes = new QWidget(this);
        auto* fields = new QVBoxLayout(hashes);
        fields->setContentsMargins(0, 0, 0, 0);
        fields->setSpacing(6);
        const auto hash = [&](const QString& title, const char* name) {
            fields->addWidget(label(hashes, title));
            auto* value = new QLineEdit(hashes);
            value->setObjectName(QString::fromLatin1(name));
            value->setReadOnly(true);
            value->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
            fields->addWidget(value);
            return value;
        };
        flash_hash_ = hash(ui("Flash SHA-256"), "rom-flash-sha256");
        boot_hash_ = hash(QStringLiteral("Bootcode SHA-256"), "rom-boot-sha256");
        os_hash_ = hash(QStringLiteral("OS SHA-256"), "rom-os-sha256");
        hashes->hide();
        layout->addWidget(hashes);
        connect(toggle, &QToolButton::toggled, hashes, [toggle, hashes](bool checked) {
            toggle->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
            hashes->setVisible(checked);
        });
    }

    void clear() {
        for (auto* value : {profile_, cpu_, firmware_, boot_})
            value->clear();
        for (auto* value : {flash_hash_, boot_hash_, os_hash_})
            value->clear();
    }

    void show_identity(const RomIdentity& identity) {
        profile_->setText(identity.profile_id == gii_sh4a.id ? ui("fx-9860GII family")
                                                             : from_view(identity.profile_id));
        profile_->setToolTip(from_view(identity.profile_id));
        cpu_->setText(from_view(find_profile(identity.profile_id).soc));
        firmware_->setText(identity.os_version.empty() ? ui("Unverified")
                                                       : from_view(identity.os_version));
        boot_->setText(identity.reference_bootcode ? ui("Reference match") : ui("Unverified"));
        flash_hash_->setText(QString::fromStdString(identity.sha256));
        boot_hash_->setText(QString::fromStdString(identity.boot_sha256));
        os_hash_->setText(QString::fromStdString(identity.os_sha256));
        for (auto* value : {flash_hash_, boot_hash_, os_hash_})
            value->setCursorPosition(0);
    }

  private:
    QLabel *profile_, *cpu_, *firmware_, *boot_;
    QLineEdit *flash_hash_, *boot_hash_, *os_hash_;
};

struct AcquiredRom {
    QString path;
    std::vector<u8> bytes;
};

std::optional<AcquiredRom> acquire_rom(QWidget* parent) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("rom-acquire-dialog"));
    dialog.setWindowTitle(ui("Acquire ROM from calculator…"));
    auto* layout = dialog_layout(dialog, 500);
    layout->addWidget(heading(&dialog, ui("Connect your calculator")));
    auto* guide = panel(&dialog);
    auto* steps = new QGridLayout(guide);
    steps->setContentsMargins(16, 14, 16, 14);
    steps->setHorizontalSpacing(12);
    steps->setVerticalSpacing(12);
    const std::array instructions{
        ui("Install E98DUMP.G1A and open the add-in."),
        ui("Connect the USB cable. Press EXE on the calculator."),
        ui("Start receiving below, then press EXE again when connected.")};
    for (int i = 0; i < int(instructions.size()); ++i) {
        steps->addWidget(heading(guide, QString::number(i + 1), 14), i, 0, Qt::AlignTop);
        steps->addWidget(label(guide, instructions[std::size_t(i)]), i, 1);
    }
    steps->setColumnStretch(1, 1);
    layout->addWidget(guide);
#ifdef Q_OS_WIN
    layout->addWidget(label(&dialog, ui("Windows may require WinUSB for the dump add-in.")));
#endif
    auto* status =
        label(&dialog, host_usb_available() ? ui("Ready to receive")
                                            : ui("USB reception is unavailable in this build."));
    status->setObjectName(QStringLiteral("rom-capture-status"));
    layout->addWidget(status);
    auto* progress = new QProgressBar(&dialog);
    progress->setObjectName(QStringLiteral("rom-capture-progress"));
    progress->setRange(0, int(gii_sh4a.flash_bytes + capture_overhead));
    progress->setValue(0);
    layout->addWidget(progress);
    layout->addStretch(1);
    auto* footer = new QHBoxLayout;
    footer->addStretch(1);
    auto* cancel = button(&dialog, ui("Cancel"));
    auto* native = button(&dialog, ui("Receive via USB"));
    native->setObjectName(QStringLiteral("rom-capture-native"));
    native->setEnabled(host_usb_available());
    auto* save = button(&dialog, ui("Save ROM"));
    save->setObjectName(QStringLiteral("rom-capture-save"));
    save->setEnabled(false);
    save->hide();
    footer->addWidget(cancel);
    footer->addWidget(native);
    footer->addWidget(save);
    layout->addLayout(footer);
    native->setDefault(true);
    std::optional<RomCapture> captured;
    std::optional<AcquiredRom> result;
    UsbCaptureStatus usb_status;
    std::future<RomCapture> usb_task;
    QTimer poll;
    poll.setInterval(100);
    const auto idle = [&] {
        native->setText(ui("Receive via USB"));
        native->setEnabled(host_usb_available());
        native->setDefault(true);
    };
    QObject::connect(native, &QPushButton::clicked, &dialog, [&] {
        if (usb_task.valid()) {
            usb_status.cancelled = true;
            native->setEnabled(false);
            return;
        }
        captured.reset();
        save->setEnabled(false);
        usb_status.cancelled = false;
        usb_status.connected = false;
        usb_status.bytes = 0;
        progress->setValue(0);
        native->setText(ui("Stop capture"));
        status->setText(ui("Waiting for calculator. Confirm EXE in the dump add-in."));
        try {
            usb_task = std::async(std::launch::async,
                                  [&usb_status] { return receive_usb_rom(usb_status); });
            poll.start();
        } catch (const std::exception& error) {
            idle();
            status->setText(QString::fromUtf8(error.what()));
        }
    });
    QObject::connect(&poll, &QTimer::timeout, &dialog, [&] {
        using namespace std::chrono_literals;
        const auto bytes = usb_status.bytes.load();
        progress->setValue(int(bytes));
        if (usb_status.connected && !usb_status.cancelled)
            status->setText(bytes ? ui("Receiving ROM over USB…")
                                  : ui("Connected. Press EXE to start transfer."));
        if (!usb_task.valid() || usb_task.wait_for(0ms) != std::future_status::ready)
            return;
        poll.stop();
        idle();
        try {
            auto next = usb_task.get();
            if (usb_status.cancelled)
                throw Fault(ui("Capture cancelled").toStdString());
            status->setText(ui("Complete capture; CRC32 verified."));
            captured = std::move(next);
            progress->setValue(progress->maximum());
            native->hide();
            save->setEnabled(true);
            save->show();
            save->setDefault(true);
        } catch (const std::exception& error) {
            status->setText(usb_status.cancelled ? ui("Capture cancelled")
                                                 : QString::fromUtf8(error.what()));
        }
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        if (!captured)
            return;
        const auto path = QFileDialog::getSaveFileName(
            &dialog, ui("Save raw ROM…"), QStringLiteral("calculator.bin"),
            ui("Flash (*.bin *.BIN);;All files (*)"), nullptr, QFileDialog::DontConfirmOverwrite);
        if (path.isEmpty())
            return;
        try {
            write_new(path, captured->image);
            result = AcquiredRom{QFileInfo(path).absoluteFilePath(), std::move(captured->image)};
            dialog.accept();
        } catch (const std::exception& error) {
            status->setText(QString::fromUtf8(error.what()));
        }
    });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    dialog.resize(540, 325);
    dialog.exec();
    poll.stop();
    usb_status.cancelled = true;
    if (usb_task.valid())
        usb_task.wait();
    return result;
}

QPixmap calculator_mark() {
    QPixmap image(128, 128);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#263748")));
    painter.drawRoundedRect(QRectF(9, 3, 46, 58), 9, 9);
    painter.setBrush(QColor(QStringLiteral("#CBDCC6")));
    painter.drawRoundedRect(QRectF(15, 10, 34, 17), 3, 3);
    painter.setPen(QPen(QColor(QStringLiteral("#516C55")), 2));
    painter.drawLine(QPointF(20, 23), QPointF(27, 17));
    painter.drawLine(QPointF(27, 17), QPointF(33, 21));
    painter.drawLine(QPointF(33, 21), QPointF(44, 14));
    painter.setPen(Qt::NoPen);
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col) {
            painter.setBrush(QColor(row == 0 && col == 0 ? "#D49A57" : "#8297AA"));
            painter.drawRoundedRect(QRectF(16 + 12 * col, 32 + 8 * row, 8, 5), 1.5, 1.5);
        }
    painter.end();
    image.setDevicePixelRatio(2);
    return image;
}
} // namespace

std::optional<RomSelection> select_rom(QWidget* parent) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("rom-wizard-dialog"));
    dialog.setWindowTitle(ui("ROM wizard…"));
    auto* layout = dialog_layout(dialog, 540);
    auto* step = label(&dialog, ui("Step %1 of %2").arg(1).arg(2));
    auto* title = heading(&dialog, ui("Choose a ROM"));
    layout->addWidget(step);
    layout->addWidget(title);
    auto* pages = new QStackedWidget(&dialog);
    pages->setObjectName(QStringLiteral("rom-wizard-pages"));
    auto* source = new QWidget(pages);
    auto* sources = new QVBoxLayout(source);
    sources->setContentsMargins(0, 0, 0, 0);
    sources->setSpacing(16);
    sources->addWidget(
        label(source, ui("Select a complete 4 MiB flash backup from your own SH4A calculator.")));
    auto* file_card = panel(source);
    auto* file_layout = new QVBoxLayout(file_card);
    file_layout->setContentsMargins(16, 14, 16, 14);
    file_layout->addWidget(heading(file_card, ui("ROM file"), 12));
    auto* file_row = new QHBoxLayout;
    auto* path = new QLineEdit(file_card);
    path->setObjectName(QStringLiteral("rom-wizard-path"));
    path->setPlaceholderText(QStringLiteral("calculator.bin"));
    path->setMinimumHeight(30);
    auto* choose = button(file_card, ui("Browse…"));
    file_row->addWidget(path, 1);
    file_row->addWidget(choose);
    file_layout->addLayout(file_row);
    auto* error = label(file_card);
    error->setObjectName(QStringLiteral("rom-wizard-error"));
    error->hide();
    file_layout->addWidget(error);
    sources->addWidget(file_card);
    auto* device_card = panel(source);
    auto* device_layout = new QHBoxLayout(device_card);
    device_layout->setContentsMargins(16, 14, 16, 14);
    auto* device_text = new QVBoxLayout;
    device_text->addWidget(heading(device_card, ui("From a calculator"), 12));
    device_text->addWidget(label(device_card, ui("Transfer a ROM backup over USB.")));
    device_layout->addLayout(device_text, 1);
    auto* acquire = button(device_card, ui("Acquire ROM…"));
    acquire->setObjectName(QStringLiteral("rom-wizard-acquire"));
    device_layout->addWidget(acquire, 0, Qt::AlignVCenter);
    sources->addWidget(device_card);
    sources->addStretch(1);
    pages->addWidget(source);
    auto* review = new QWidget(pages);
    auto* review_layout = new QVBoxLayout(review);
    review_layout->setContentsMargins(0, 0, 0, 0);
    review_layout->setSpacing(12);
    auto* filename = heading(review, QString{}, 12);
    filename->setObjectName(QStringLiteral("rom-wizard-filename"));
    review_layout->addWidget(filename);
    auto* summary_row = new QHBoxLayout;
    auto* summary_icon = new QLabel(review);
    auto* summary = label(review);
    summary->setObjectName(QStringLiteral("rom-wizard-summary"));
    summary_row->addWidget(summary_icon, 0, Qt::AlignTop);
    summary_row->addWidget(summary, 1);
    review_layout->addLayout(summary_row);
    auto* details = new RomDetails(review);
    review_layout->addWidget(details);
    auto* acknowledge = new QCheckBox(ui("Open unverified firmware anyway"), review);
    acknowledge->setObjectName(QStringLiteral("rom-wizard-acknowledge"));
    acknowledge->hide();
    review_layout->addWidget(acknowledge);
    review_layout->addStretch(1);
    pages->addWidget(review);
    layout->addWidget(pages, 1);
    layout->addWidget(separator(&dialog));
    auto* footer = new QHBoxLayout;
    auto* back = button(&dialog, ui("Back"));
    back->setObjectName(QStringLiteral("rom-wizard-back"));
    auto* inspect = button(&dialog, ui("Next"));
    inspect->setObjectName(QStringLiteral("rom-wizard-inspect"));
    auto* open = button(&dialog, ui("Open"));
    open->setObjectName(QStringLiteral("rom-wizard-open"));
    auto* cancel = button(&dialog, ui("Cancel"));
    footer->addWidget(back);
    footer->addStretch(1);
    footer->addWidget(cancel);
    footer->addWidget(inspect);
    footer->addWidget(open);
    layout->addLayout(footer);
    QString selected;
    std::unique_ptr<Machine> inspected;
    bool verified = false;
    const auto show_page = [&](bool reviewed) {
        pages->setCurrentIndex(reviewed ? 1 : 0);
        step->setText(ui("Step %1 of %2").arg(reviewed ? 2 : 1).arg(2));
        title->setText(reviewed ? ui("Review ROM") : ui("Choose a ROM"));
        back->setVisible(reviewed);
        open->setVisible(reviewed);
        inspect->setVisible(!reviewed);
        if (reviewed)
            open->setDefault(true);
        else
            inspect->setDefault(true);
    };
    const auto reset = [&] {
        inspected.reset();
        selected.clear();
        verified = false;
        details->clear();
        summary->clear();
        error->clear();
        error->hide();
        acknowledge->setChecked(false);
        acknowledge->hide();
        open->setEnabled(false);
        inspect->setEnabled(!path->text().trimmed().isEmpty());
        show_page(false);
    };
    const auto inspect_image = [&](const QString& absolute, std::span<const u8> bytes) {
        const auto identity = identify_rom(bytes);
        auto next = std::make_unique<Machine>(bytes, false, std::nullopt, identity.profile_id);
        details->show_identity(identity);
        summary->setText(identity_summary(identity));
        filename->setText(QFileInfo(absolute).fileName() + QStringLiteral("  ·  4 MiB"));
        filename->setToolTip(absolute);
        verified = identity.known_firmware();
        const auto symbol = verified ? QStyle::SP_DialogApplyButton : QStyle::SP_MessageBoxWarning;
        summary_icon->setPixmap(dialog.style()->standardIcon(symbol).pixmap(18, 18));
        acknowledge->setVisible(!verified);
        selected = absolute;
        inspected = std::move(next);
        open->setEnabled(verified);
        show_page(true);
    };
    const auto show_error = [&](const std::exception& e) {
        error->setText(QString::fromUtf8(e.what()));
        error->show();
    };
    const auto check = [&] {
        reset();
        try {
            const auto absolute = QFileInfo(path->text()).absoluteFilePath();
            auto capture =
                decode_rom_capture(load_bytes(absolute, gii_sh4a.flash_bytes + capture_overhead));
            // Existing framed captures are converted to a separate raw backup so
            // reopening and snapshots continue to use the original raw baseline.
            if (capture.checksummed) {
                const auto output = QFileDialog::getSaveFileName(
                    &dialog, ui("Save raw ROM…"), QStringLiteral("calculator.bin"),
                    ui("Flash (*.bin *.BIN);;All files (*)"), nullptr,
                    QFileDialog::DontConfirmOverwrite);
                if (output.isEmpty())
                    return;
                write_new(output, capture.image);
                path->setText(QFileInfo(output).absoluteFilePath());
                inspect_image(path->text(), capture.image);
            } else {
                inspect_image(absolute, capture.image);
            }
        } catch (const std::exception& e) {
            show_error(e);
        }
    };
    QObject::connect(acquire, &QPushButton::clicked, &dialog, [&] {
        if (auto acquired = acquire_rom(&dialog)) {
            path->setText(acquired->path);
            reset();
            try {
                inspect_image(acquired->path, acquired->bytes);
            } catch (const std::exception& e) {
                show_error(e);
            }
        }
    });
    QObject::connect(back, &QPushButton::clicked, &dialog, reset);
    QObject::connect(path, &QLineEdit::textChanged, &dialog, reset);
    QObject::connect(path, &QLineEdit::returnPressed, &dialog, check);
    QObject::connect(inspect, &QPushButton::clicked, &dialog, check);
    QObject::connect(choose, &QPushButton::clicked, &dialog, [&] {
        const auto chosen = QFileDialog::getOpenFileName(&dialog, ui("Open ROM"), path->text(),
                                                         ui("Flash (*.bin *.BIN);;All files (*)"));
        if (!chosen.isEmpty()) {
            path->setText(chosen);
            check();
        }
    });
    QObject::connect(acknowledge, &QCheckBox::toggled, &dialog,
                     [&](bool accepted) { open->setEnabled(inspected && (verified || accepted)); });
    QObject::connect(open, &QPushButton::clicked, &dialog, [&] {
        if (inspected && (verified || acknowledge->isChecked()))
            dialog.accept();
    });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    reset();
    dialog.resize(590, 390);
    if (dialog.exec() == QDialog::Accepted && inspected)
        return RomSelection{std::move(selected), std::move(inspected)};
    return std::nullopt;
}

void show_rom_information(QWidget* parent, const RomIdentity& identity) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("rom-information-dialog"));
    dialog.setWindowTitle(ui("ROM information…"));
    auto* layout = dialog_layout(dialog, 500);
    layout->addWidget(heading(&dialog, ui("Original flash baseline")));
    layout->addWidget(label(&dialog, identity_summary(identity)));
    auto* details = new RomDetails(&dialog);
    details->show_identity(identity);
    layout->addWidget(details);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.resize(550, 290);
    dialog.exec();
}

void show_about(QWidget* parent) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("about-emu98-dialog"));
    dialog.setWindowTitle(ui("About Emu98"));
    auto* layout = dialog_layout(dialog, 390);
    auto* hero = new QHBoxLayout;
    hero->setSpacing(16);
    auto* mark = new QLabel(&dialog);
    mark->setPixmap(calculator_mark());
    hero->addWidget(mark, 0, Qt::AlignVCenter);
    auto* brand = new QVBoxLayout;
    auto* title = heading(&dialog, QStringLiteral("Emu98"), 24);
    title->setObjectName(QStringLiteral("about-title"));
    brand->setSpacing(3);
    brand->addWidget(title);
    brand->addWidget(label(&dialog, ui("Graphing calculator emulator")));
    brand->addWidget(label(&dialog, ui("Version %1").arg(QCoreApplication::applicationVersion())));
    hero->addLayout(brand, 1);
    layout->addLayout(hero);
    layout->addWidget(separator(&dialog));
    auto* info = new QGridLayout;
    info->setHorizontalSpacing(24);
    info->setVerticalSpacing(9);
    const auto row = [&](int i, const QString& key, const QString& value) {
        info->addWidget(label(&dialog, key), i, 0);
        auto* text = label(&dialog, value);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        info->addWidget(text, i, 1, Qt::AlignRight);
    };
    row(0, ui("Architecture"), QStringLiteral("SuperH SH4A"));
    row(1, QStringLiteral("Qt"), QString::fromLatin1(qVersion()));
    row(2, ui("License"), QStringLiteral("MIT"));
    info->setColumnStretch(1, 1);
    layout->addLayout(info);
    auto* link = new QLabel(
        QStringLiteral("<a href=\"https://github.com/maxmixalex/emu98\">GitHub</a>"), &dialog);
    link->setOpenExternalLinks(true);
    auto* footer = new QHBoxLayout;
    footer->addWidget(link);
    footer->addStretch(1);
    auto* close = button(&dialog, ui("Close"));
    close->setDefault(true);
    footer->addWidget(close);
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
    layout->addLayout(footer);
    dialog.resize(410, 245);
    dialog.exec();
}
} // namespace emu98::desktop
