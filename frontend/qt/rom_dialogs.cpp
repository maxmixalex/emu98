#include "workbench.hpp"
#include <QStandardItemModel>
#include "desktop_shell.hpp"
#include <QMap>
#include "resource_library.hpp"
#include "rom_dialogs.hpp"
#include "skin.hpp"
#include "host_usb_rom.hpp"
#include "localization.hpp"
#include "emu98/rom_capture.hpp"

#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QSaveFile>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QLocale>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QProgressBar>
#include <QPlainTextEdit>
#include <QComboBox>
#include <QScreen>
#include <QPushButton>
#include <QPainter>
#include <QRegularExpression>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>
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

void write_export(const QString& path, std::span<const u8> bytes) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(reinterpret_cast<const char*>(bytes.data()), qint64(bytes.size())) !=
            qint64(bytes.size()))
        throw Fault(file.errorString().toStdString());
    FileSdImage::check_export_target(std::filesystem::path(path.toStdU16String()));
    if (!file.commit())
        throw Fault(file.errorString().toStdString());
}

namespace {
QString from_view(std::string_view text) {
    return QString::fromUtf8(text.data(), qsizetype(text.size()));
}

QLabel* label(QWidget* parent, const QString& text = {}) {
    auto* result = new QLabel(text, parent);
    result->setTextFormat(Qt::PlainText);
    result->setWordWrap(true);
    return result;
}

QPushButton* button(QWidget* parent, const QString& text) {
    auto* result = new QPushButton(text, parent);
    result->setAutoDefault(false);
    return result;
}

void cleanup_companion(QWidget* parent, UsbCaptureStatus& status) {
    QDialog dialog(parent);
    dialog.setWindowTitle(ui("Remove dump program"));
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(label(&dialog, ui("Exit E98Dump and reconnect the same calculator in "
                                        "DataTrans mode on the same USB port.")));
    auto* busy = new QProgressBar(&dialog);
    busy->setRange(0, 0);
    layout->addWidget(busy);
    auto* cancel = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(cancel);
    status.cancelled = false;
    try {
        auto task = std::async(std::launch::async, [&status] { return cleanup_usb_rom(status); });
        QTimer poll;
        poll.setInterval(100);
        QObject::connect(&poll, &QTimer::timeout, &dialog, [&] {
            if (task.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
                dialog.accept();
        });
        QObject::connect(cancel, &QDialogButtonBox::rejected, &dialog, [&] {
            status.cancelled = true;
            cancel->setEnabled(false);
        });
        poll.start();
        dialog.exec();
        poll.stop();
        status.cancelled = true;
        (void)task.get();
        QMessageBox::information(parent, ui("ROM saved"),
                                 ui("The dump program is no longer on the calculator."));
    } catch (const std::exception& error) {
        QMessageBox::warning(parent, ui("ROM saved"),
                             ui("The ROM is saved. Dump program removal was not confirmed: %1")
                                 .arg(localized_error(error.what())));
    }
}

struct AcquiredRom {
    QString path;
    std::vector<u8> bytes;
};

std::optional<AcquiredRom> acquire_rom(QWidget* parent, bool test_mode) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("rom-acquire-dialog"));
    dialog.setWindowTitle(ui("Acquire ROM from calculator…"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* dumper = new QPushButton(ui("Save dump program…"), &dialog);
    dumper->setObjectName(QStringLiteral("rom-dumper-save"));
    const auto app_dir = QCoreApplication::applicationDirPath();
    const auto companion_dir = app_dir + QStringLiteral("/resources/rom-dumper/");
    const auto native_companion = companion_dir + QStringLiteral("E98DUMP-NATIVE.G1A");
    const auto companion = QFileInfo(native_companion).isFile()
                               ? native_companion
                               : companion_dir + QStringLiteral("E98DUMP.G1A");
    const bool bundled = QFileInfo(companion).isFile();
    dumper->setVisible(bundled);
    layout->addWidget(dumper, 0, Qt::AlignLeft);
    if (!bundled)
        layout->addWidget(label(&dialog, ui("The dump program is not included in this build.")));
    QObject::connect(dumper, &QPushButton::clicked, &dialog, [&] {
        const auto path = QFileDialog::getSaveFileName(
            &dialog, ui("Save dump program…"),
            QDir(file_dialog_directory()).filePath(QStringLiteral("E98DUMP.G1A")),
            QStringLiteral("Add-in (*.G1A)"));
        if (path.isEmpty())
            return;
        try {
            write_export(path, load_bytes(companion, 768 * 1024));
        } catch (const std::exception& error) {
            QMessageBox::warning(&dialog, ui("Save dump program…"), localized_error(error.what()));
        }
    });
    if (bundled)
        layout->insertWidget(
            0, label(&dialog,
                     ui("Connect in DataTrans mode. The dump program installs automatically.")));
    else
        layout->insertWidget(0, label(&dialog, ui("Install E98DUMP.G1A and open the add-in.")));
    layout->addSpacing(8);
    auto* status =
        label(&dialog, host_usb_available() ? ui("Ready to receive")
                                            : ui("USB reception is unavailable in this build."));
    status->setObjectName(QStringLiteral("rom-capture-status"));
    layout->addWidget(status);
    auto* progress = new QProgressBar(&dialog);
    progress->setObjectName(QStringLiteral("rom-capture-progress"));
    progress->setRange(0, int(gii_sh4a.flash_bytes + capture_overhead));
    progress->setValue(0);
    progress->setFormat(QStringLiteral("%v / %m B (%p%)"));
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
        native->show();
        native->setEnabled(host_usb_available());
        native->setDefault(true);
        dumper->setEnabled(true);
    };
    QObject::connect(native, &QPushButton::clicked, &dialog, [&] {
        if (usb_task.valid()) {
            usb_status.cancelled = true;
            native->setEnabled(false);
            return;
        }
        if (test_mode)
            return; // Self-tests must never open a real USB device.
        captured.reset();
        dumper->setEnabled(false);
        save->setEnabled(false);
        usb_status.cancelled = false;
        usb_status.phase = UsbCapturePhase::waiting;
        usb_status.bytes = 0;
        usb_status.total = 0;
        progress->setRange(0, 0);
        native->hide();
        status->setText(ui("Waiting for calculator…"));
        try {
            auto program = bundled ? load_bytes(companion, 128 * 1024) : std::vector<u8>{};
            usb_task = std::async(std::launch::async, [&usb_status, program = std::move(program)] {
                return receive_usb_rom(usb_status, program);
            });
            poll.start();
        } catch (const std::exception& error) {
            idle();
            progress->setRange(0, int(gii_sh4a.flash_bytes + capture_overhead));
            progress->setValue(0);
            status->setText(localized_error(error.what()));
        }
    });
    QObject::connect(&poll, &QTimer::timeout, &dialog, [&] {
        using namespace std::chrono_literals;
        const auto phase = usb_status.phase.load();
        const auto total = usb_status.total.load();
        const auto done = usb_status.bytes.load();
        progress->setRange(0, int(total));
        if (total)
            progress->setValue(int((std::min)(done, total)));
        if (!usb_status.cancelled) {
            switch (phase) {
            case UsbCapturePhase::waiting:
                status->setText(ui("Waiting for calculator…"));
                break;
            case UsbCapturePhase::checking:
                status->setText(ui("Checking calculator…"));
                break;
            case UsbCapturePhase::installing:
                status->setText(ui("Installing dump program…"));
                break;
            case UsbCapturePhase::verifying:
                status->setText(ui("Verifying dump program…"));
                break;
            case UsbCapturePhase::launch:
                status->setText(
                    ui("Open E98Dump from the calculator menu. Press EXE if prompted."));
                break;
            case UsbCapturePhase::receiving:
                status->setText(ui("Receiving ROM over USB…"));
                break;
            }
        }
        if (!usb_task.valid() || usb_task.wait_for(0ms) != std::future_status::ready)
            return;
        poll.stop();
        idle();
        progress->setRange(0, int(gii_sh4a.flash_bytes + capture_overhead));
        try {
            auto next = usb_task.get();
            if (usb_status.cancelled)
                throw Fault(ui("Capture cancelled").toStdString());
            status->setText(ui("Transfer complete."));
            captured = std::move(next);
            progress->setValue(progress->maximum());
            native->hide();
            save->setEnabled(true);
            save->show();
            save->setDefault(true);
        } catch (const std::exception& error) {
            progress->setValue(0);
            status->setText(usb_status.cancelled ? ui("Capture cancelled")
                                                 : localized_error(error.what()));
        }
    });
    QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
        if (!captured)
            return;
        const auto path = QFileDialog::getSaveFileName(
            &dialog, ui("Save raw ROM…"),
            QDir(file_dialog_directory()).filePath(QStringLiteral("calculator.bin")),
            ui("Flash (*.bin *.BIN);;All files (*)"));
        if (path.isEmpty())
            return;
        try {
            write_export(path, captured->image);
            if (!test_mode && !usb_status.device_family.empty())
                remember_acquired_rom_family(sha256(captured->image), usb_status.device_family);
            result = AcquiredRom{QFileInfo(path).absoluteFilePath(), std::move(captured->image)};
            // Saving is independent of the optional cleanup transaction.
            // A failed cleanup must never invalidate the saved backup.
            if (!usb_status.verified_companion.empty() &&
                QMessageBox::question(
                    &dialog, ui("ROM saved"), ui("Remove E98DUMP.G1A from the calculator?"),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
                cleanup_companion(&dialog, usb_status);
            }
            dialog.accept();
        } catch (const std::exception& error) {
            status->setText(localized_error(error.what()));
        }
    });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    dialog.resize(440, dialog.sizeHint().height());
    // Selecting acquisition is the start action; no second desktop click.
    if (!test_mode && host_usb_available())
        QTimer::singleShot(0, native, &QPushButton::click);
    dialog.exec();
    poll.stop();
    usb_status.cancelled = true;
    if (usb_task.valid())
        usb_task.wait();
    return result;
}

} // namespace

std::optional<RomSelection> open_rom_file(QWidget* parent) {
    const auto path = QFileDialog::getOpenFileName(parent, ui("Open ROM"), file_dialog_directory(),
                                                   ui("Flash (*.bin *.BIN);;All files (*)"));
    if (path.isEmpty())
        return std::nullopt;
    return open_rom_path(parent, path);
}

std::optional<RomSelection> open_rom_path(QWidget* parent, const QString& path) {
    try {
        const auto bytes = load_bytes(path, giii_sh4a_research.flash_bytes);
        auto capture = decode_rom_capture(bytes);
        auto machine = Machine::open_image(capture.image);
        QString selected = QFileInfo(path).absoluteFilePath();
        if (capture.checksummed) {
            const auto output = QFileDialog::getSaveFileName(
                parent, ui("Save raw ROM…"),
                QDir(file_dialog_directory()).filePath(QStringLiteral("calculator.bin")),
                ui("Flash (*.bin *.BIN);;All files (*)"));
            if (output.isEmpty())
                return std::nullopt;
            write_export(output, capture.image);
            selected = QFileInfo(output).absoluteFilePath();
        }
        return RomSelection{std::move(selected), std::move(machine)};
    } catch (const std::exception& error) {
        QMessageBox::warning(parent, ui("Unable to open flash"), localized_error(error.what()));
        return std::nullopt;
    }
}

std::optional<RomSelection> select_rom(QWidget* parent, bool test_mode) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("rom-wizard-dialog"));
    dialog.setWindowTitle(ui("ROM setup"));
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(20, 20, 20, 16);
    layout->setSpacing(12);
    auto* heading = label(&dialog, ui("ROM setup"));
    auto title_font = heading->font();
    title_font.setPointSize(title_font.pointSize() + 5);
    title_font.setBold(true);
    heading->setFont(title_font);
    layout->addWidget(heading);
    layout->addWidget(label(&dialog, ui("Open a ROM backup or create one from your calculator.")));
    auto* open = new QPushButton(ui("Open ROM…"), &dialog);
    open->setObjectName(QStringLiteral("rom-wizard-open"));
    open->setIcon(dialog.style()->standardIcon(QStyle::SP_DialogOpenButton));
    auto* acquire = new QPushButton(ui("Acquire ROM…"), &dialog);
    acquire->setObjectName(QStringLiteral("rom-wizard-acquire"));
    acquire->setIcon(dialog.style()->standardIcon(QStyle::SP_DriveHDIcon));
    const auto choice = [&](QPushButton* action, const QString& description) {
        auto* frame = new QFrame(&dialog);
        frame->setFrameShape(QFrame::StyledPanel);
        auto* card = new QVBoxLayout(frame);
        card->setContentsMargins(14, 12, 14, 12);
        action->setMinimumHeight(34);
        action->setIconSize(QSize(24, 24));
        action->setStyleSheet(QStringLiteral("text-align: left; padding: 4px 8px;"));
        card->addWidget(action);
        card->addWidget(label(frame, description));
        layout->addWidget(frame);
    };
    choice(open, ui("Use an existing Flash backup on this computer."));
    choice(acquire, ui("Connect a supported calculator over USB and save a ROM backup."));
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    open->setDefault(true);
    std::optional<RomSelection> selected;
    QObject::connect(open, &QPushButton::clicked, &dialog, [&] {
        selected = open_rom_file(&dialog);
        if (selected)
            dialog.accept();
    });
    QObject::connect(acquire, &QPushButton::clicked, &dialog, [&] {
        if (auto acquired = acquire_rom(&dialog, test_mode)) {
            try {
                selected = RomSelection{std::move(acquired->path),
                                        std::make_unique<Machine>(acquired->bytes)};
                dialog.accept();
            } catch (const std::exception& error) {
                QMessageBox::warning(&dialog, ui("Unable to open flash"),
                                     localized_error(error.what()));
            }
        }
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    dialog.resize(480, dialog.sizeHint().height());
    if (dialog.exec() == QDialog::Accepted)
        return selected;
    return std::nullopt;
}

void show_rom_information(QWidget* parent, const RomIdentity& identity, const QString& path,
                          const MachineProfile* running_profile) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("rom-information-dialog"));
    dialog.setWindowTitle(ui("ROM information…"));
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);
    const auto& profile = running_profile ? *running_profile : find_profile(identity.profile_id);
    const bool giii = profile.id == giii_sh4a_research.id;
    auto* hardware = new QGroupBox(ui("Hardware"), &dialog);
    auto* firmware = new QGroupBox(ui("Firmware"), &dialog);
    auto* side = new QHBoxLayout(hardware);
    auto* form = new QFormLayout;
    side->addLayout(form, 1);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setContentsMargins(10, 10, 10, 10);
    form->setHorizontalSpacing(20);
    form->setVerticalSpacing(6);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    const auto field = [&](const QString& field_title, const QString& text, const char* name) {
        auto* value = label(&dialog, text);
        value->setObjectName(QString::fromLatin1(name));
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        form->addRow(field_title, value);
        return value;
    };
    field(ui("Machine profile"),
          giii                                           ? QStringLiteral("GIII (SH4A)")
          : profile.architecture == CpuArchitecture::sh3 ? QStringLiteral("SH3")
                                                         : QStringLiteral("GII (SH4A)"),
          "rom-profile");
    field(ui("Processor"), from_view(profile.soc).section(QStringLiteral(" ("), 0, 0),
          "rom-processor");
    const auto slot = identity.sd_slot();
    field(ui("SD card slot"), slot ? (*slot ? ui("Yes") : ui("No")) : ui("Unknown"), "rom-sd-slot");
    if (giii && running_profile)
        field(QStringLiteral("GPIO Q (Q2 Q1 Q0)"),
              QStringLiteral("%1").arg(unsigned(profile.port_q_inputs), 3, 2, QLatin1Char('0')),
              "rom-port-q");
    const auto id = giii                              ? identity.observed_board_code
                    : identity.os_hardware_id.empty() ? identity.boot_hardware_id
                                                      : identity.os_hardware_id;
    field(ui("Hardware identifier"), id.empty() ? ui("Unknown") : QString::fromStdString(id),
          "rom-hardware-id");
    const auto acquired = acquired_rom_family(identity.sha256);
    if (!acquired.empty())
        field(ui("DataTrans family"), QString::fromStdString(acquired), "rom-acquired-family");
    const auto match = match_rom_skin(identity, path, acquired);
    field(ui("Suggested skin"), skin_title(load_skin(match.path).name), "rom-suggested-skin");
    field(ui("Flash capacity"), display_size(profile.flash_bytes), "rom-flash-size");
    field(ui("RAM capacity"), display_size(profile.ram_bytes), "rom-ram-size");
    field(ui("Model clock"),
          QStringLiteral("%1 MHz").arg(double(profile.model_ips) / 1e6, 0, 'f', 4), "rom-clock");
    auto* photo = new QLabel(hardware);
    photo->setObjectName("rom-suggested-image");
    photo->setToolTip(skin_title(load_skin(match.path).name));
    const auto bounds = QSize(142, 224);
    auto image = machine_thumbnail(match.path, bounds * dialog.devicePixelRatioF());
    image.setDevicePixelRatio(dialog.devicePixelRatioF());
    photo->setPixmap(image);
    side->addWidget(photo, 0, Qt::AlignCenter);
    layout->addWidget(hardware);
    form = new QFormLayout(firmware);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setContentsMargins(10, 10, 10, 10);
    form->setHorizontalSpacing(20);
    form->setVerticalSpacing(6);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    field(ui("ROM file"), QFileInfo(path).fileName(), "rom-filename");
    field(ui("Firmware"),
          identity.os_version.empty() ? ui("Unknown") : from_view(identity.os_version),
          "rom-firmware");
    // ID bytes can be mixed-case ASCII. Hex preserves all eight bytes
    // without implying that a case serial can be recovered from this ROM.
    const auto device = QByteArray::fromStdString(identity.serial_number);
    auto* device_id =
        field(ui("Device ID"),
              device.isEmpty() ? ui("Unknown") : QString::fromLatin1(device.toHex().toUpper()),
              "rom-device-id");
    if (!device.isEmpty())
        device_id->setToolTip(
            ui("Boot sector ID (ASCII): %1. The serial number on the case may differ.")
                .arg(QString::fromLatin1(device)));
    field(ui("Bootcode date"),
          identity.boot_date.empty() ? ui("Unknown") : from_view(identity.boot_date),
          "rom-boot-date");
    field(ui("Source path"), path, "rom-source-path");
    layout->addWidget(firmware);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    size_desktop_window(dialog, {460, 320}, {600, 450});
    dialog.exec();
}

void show_about(QWidget* parent) {
    QDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("about-emu98-dialog"));
    dialog.setWindowTitle(ui("About Emu98"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* header = new QHBoxLayout;
    auto* logo = new QLabel(&dialog);
    logo->setObjectName(QStringLiteral("about-logo"));
    logo->setPixmap(QPixmap(QStringLiteral(":/icons/emu98-128.png")));
    header->addWidget(logo, 0, Qt::AlignTop);
    auto* identity = new QVBoxLayout;
    auto* title = label(&dialog, QStringLiteral("Emu98"));
    title->setObjectName(QStringLiteral("about-name"));
    auto font = title->font();
    font.setPointSize(18);
    font.setBold(true);
    title->setFont(font);
    auto* row = new QHBoxLayout;
    row->addWidget(title, 0, Qt::AlignBottom);
    auto* version =
        label(&dialog, QStringLiteral("%1 “%2”").arg(QCoreApplication::applicationVersion(),
                                                     QStringLiteral(EMU98_CODENAME)));
    version->setObjectName(QStringLiteral("about-version"));
    font.setPointSize(13);
    font.setWeight(QFont::Medium);
    version->setFont(font);
    // Match the text baselines as well as the lower edges of both labels.
    const int descent = title->fontMetrics().descent() - version->fontMetrics().descent();
    if (descent > 0)
        version->setContentsMargins(0, 0, 0, descent);
    else if (descent < 0)
        title->setContentsMargins(0, 0, 0, -descent);
    row->addWidget(version, 0, Qt::AlignBottom);
    row->addStretch();
    identity->addLayout(row);
    identity->addWidget(label(&dialog, QStringLiteral("Copyright © 2026 zyf722")));
    auto* fields = new QFormLayout;
    const auto link = [&](const QString& text, const QString& url) {
        auto* value = new QLabel(&dialog);
        value->setTextFormat(Qt::RichText);
        value->setTextInteractionFlags(Qt::TextBrowserInteraction);
        value->setOpenExternalLinks(true);
        value->setText(
            QStringLiteral("<a href=\"%1\">%2</a>").arg(url.toHtmlEscaped(), text.toHtmlEscaped()));
        return value;
    };
    const auto commit = QString::fromLatin1(EMU98_BUILD_COMMIT);
    const bool valid =
        QRegularExpression(QStringLiteral("^[0-9a-fA-F]{40}$")).match(commit).hasMatch();
    auto* build = valid
                      ? link(commit.left(7),
                             QStringLiteral("https://github.com/maxmixalex/emu98/commit/") + commit)
                      : label(&dialog, ui("Unknown"));
    build->setObjectName(QStringLiteral("about-build-commit"));
    if (valid)
        build->setToolTip(commit);
    fields->addRow(ui("Build commit"), build);
    fields->addRow(ui("Build date"), label(&dialog, QString::fromLatin1(EMU98_BUILD_DATE)));
    identity->addLayout(fields);
    auto* links = new QHBoxLayout;
    links->addWidget(
        link(QStringLiteral("GitHub"), QStringLiteral("https://github.com/maxmixalex/emu98")));
    links->addWidget(
        link(QStringLiteral("GPLv3"), QStringLiteral("https://www.gnu.org/licenses/gpl-3.0.html")));
    links->addStretch();
    identity->addLayout(links);
    header->addLayout(identity, 1);
    layout->addLayout(header);
    auto* separator = new QFrame(&dialog);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    layout->addWidget(separator);
    auto* disclaimer =
        label(&dialog, ui("Emu98 is an independent, unofficial emulator. It is not affiliated "
                          "with, sponsored by, or endorsed by CASIO COMPUTER CO., LTD. CASIO and "
                          "other product names and trademarks are the property of their respective "
                          "owners."));
    disclaimer->setObjectName(QStringLiteral("about-disclaimer"));
    layout->addWidget(disclaimer);
    auto* panel = new QWidget(&dialog);
    auto* notices = new QVBoxLayout(panel);
    notices->setContentsMargins(0, 0, 0, 0);
    auto* files = new QComboBox(panel);
    files->setObjectName("about-licenses");
    files->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto* text = new QPlainTextEdit(panel);
    text->setObjectName("about-license-text");
    text->setReadOnly(true);
    text->setMinimumHeight(80);
    text->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    notices->addWidget(files);
    notices->addWidget(text);
    panel->hide();
    layout->addWidget(panel, 1);
    QObject::connect(files, &QComboBox::currentIndexChanged, &dialog, [text, files] {
        QFile license(QStringLiteral(":/licenses/") + files->currentData().toString());
        text->clear();
        if (license.open(QIODevice::ReadOnly))
            text->setPlainText(QString::fromUtf8(license.readAll()));
    });
    const QMap<QString, QString> labels{
        {"LICENSE", "Emu98 (GNU GPL v3)"},
        {"Cahute-CeCILL-2.1.txt", "Cahute (CeCILL 2.1)"},
        {"Catppuccin.txt", "Catppuccin (MIT)"},
        {"Lua.txt", "Lua (MIT)"},
        {"EmmyLua.txt", "EmmyLua (MIT)"},
        {"Pygments.txt", "Pygments (BSD 2-Clause)"},
        {"Python-Documentation.txt", "Python documentation (PSF 2)"},
        {"RosePine.txt", "Rosé Pine (MIT)"},
        {"Qt-LGPL-3.0.txt", "Qt (GNU LGPL v3)"},
        {"libusb-COPYING.txt", "libusb (GNU LGPL v2.1)"},
        {"ty-LICENSE.txt", "Astral ty (MIT)"}};
    auto entries = QDir(":/licenses").entryList(QDir::Files, QDir::Name | QDir::IgnoreCase);
    const auto add = [&](const QString& name) {
        if (entries.removeAll(name))
            files->addItem(labels.value(name, QFileInfo(name).completeBaseName()), name);
    };
    add("LICENSE");
    add("Qt-LGPL-3.0.txt");
    const auto group = [&](const QString& group_title, const QStringList& names) {
        if (!std::ranges::any_of(names,
                                 [&](const QString& name) { return entries.contains(name); }))
            return;
        auto* label_item = new QStandardItem(group_title);
        auto group_font = files->font();
        group_font.setBold(true);
        label_item->setFont(group_font);
        label_item->setFlags(Qt::NoItemFlags);
        static_cast<QStandardItemModel*>(files->model())->appendRow(label_item);
        for (const auto& name : names)
            add(name);
    };
    group(ui("Editor"),
          {"EmmyLua.txt", "Pygments.txt", "ty-LICENSE.txt", "Catppuccin.txt", "RosePine.txt"});
    group(ui("Lua scripts"), {"Lua.txt"});
    group(ui("Storage and connection"), {"Cahute-CeCILL-2.1.txt", "libusb-COPYING.txt"});
    group(ui("User manual"), {"Python-Documentation.txt"});
    const auto other = entries;
    for (const auto& name : other)
        add(name);
    files->setMaxVisibleItems(files->count());
    files->setMinimumContentsLength(28);
    auto* bottom = new QHBoxLayout;
    auto* details = new QPushButton(&dialog);
    details->setAutoDefault(false);
    details->setIconSize(QSize(12, 12));
    // Use one vector chevron at both states. Rasterize at the target DPR
    // instead of letting the platform style stretch its menu indicator.
    const auto disclosure = [details](bool expanded) {
        QPixmap image(QSize(12, 12) * details->devicePixelRatioF());
        image.setDevicePixelRatio(details->devicePixelRatioF());
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(details->palette().buttonText().color(), 1.35, Qt::SolidLine,
                            Qt::RoundCap, Qt::RoundJoin));
        painter.translate(6, 6);
        if (expanded)
            painter.rotate(-90);
        painter.drawPolyline(QPolygonF{{-1.5, -3}, {1.5, 0}, {-1.5, 3}});
        painter.end();
        details->setIcon(QIcon(image));
    };
    details->setObjectName("about-details");
    details->setText(ui("Details"));
    disclosure(false);
    bottom->addWidget(details);
    bottom->addStretch();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    buttons->button(QDialogButtonBox::Close)->setText(ui("Close"));
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    bottom->addWidget(buttons);
    layout->addLayout(bottom);
    QObject::connect(details, &QPushButton::clicked, &dialog, [&, compact = 0]() mutable {
        const bool expanded = panel->isHidden();
        if (expanded)
            compact = dialog.height();
        disclosure(expanded);
        panel->setVisible(expanded);
        layout->activate();
        const auto room = dialog.screen()->availableGeometry();
        dialog.resize(dialog.width(),
                      expanded ? std::min(compact + 214, room.height() - 60) : compact);
        if (expanded && dialog.frameGeometry().bottom() > room.bottom())
            dialog.move(dialog.x(),
                        std::max(room.top(), room.bottom() - dialog.frameGeometry().height()));
    });
    dialog.resize(540, dialog.sizeHint().height());
    dialog.exec();
}
} // namespace emu98::desktop
