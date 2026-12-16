#include "classpad.hpp"
#include "localization.hpp"
#include "rom_dialogs.hpp"
#include "emu98/classpad_session.hpp"
#include "emu98/disassembly.hpp"
#include "emu98/storage.hpp"

#include <QApplication>
#include <QDialog>
#include <QLabel>
#include <QProgressDialog>
#include <QStyle>
#include <QTreeWidget>
#include <future>
#include <QBuffer>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QGridLayout>
#include <QPushButton>
#include <QKeyEvent>
#include <QVBoxLayout>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QTouchEvent>

namespace emu98::desktop {
namespace {
using namespace classpad_bw;
QImage lcd(const Frame& frame) {
    QImage image(lcd_width, lcd_height, QImage::Format_Mono);
    image.setColorTable({qRgb(198, 211, 179), qRgb(28, 43, 47)});
    for (unsigned y = 0; y < lcd_height; ++y)
        std::copy_n(frame.bytes.data() + y * lcd_stride, lcd_stride, image.scanLine(int(y)));
    return image;
}
QImage display_image(const ClassPadSession& s) {
    if (!s.color())
        return lcd(s.board().panel_frame());
    auto pixels = s.board().color_panel().pixels();
    return QImage(reinterpret_cast<const uchar*>(pixels.data()), int(s.width()), int(s.height()),
                  int(s.width() * 2), QImage::Format_RGB16)
        .copy();
}
class Panel final : public QWidget {
    ClassPadSession& session_;
    int touch_id_ = -1;
    u64 pressed_at_ = 0;
    bool pending_up_ = false;

  public:
    explicit Panel(ClassPadSession& session) : session_(session) {
        setAttribute(Qt::WA_AcceptTouchEvents);
        setMinimumSize(200, 310);
        setCursor(Qt::CrossCursor);
    }
    QRect panel() const {
        QSize size(int(session_.width()), int(session_.touch_height()));
        size.scale(width() - 24, height() - 24, Qt::KeepAspectRatio);
        return {(width() - size.width()) / 2, (height() - size.height()) / 2, size.width(),
                size.height()};
    }
    void flush_pen() {
        if (pending_up_ && session_.board().cpu().cycles - pressed_at_ >= 3600000)
            cancel();
    }
    void cancel() {
        session_.release();
        touch_id_ = -1;
        pending_up_ = false;
    }
    void input(QPoint point, bool begin) {
        const auto area = panel();
        if (!area.contains(point)) {
            cancel();
            return;
        }
        if (begin && pending_up_)
            return;
        if (begin == session_.board().digitizer().state().down)
            return;
        point -= area.topLeft();
        session_.pen(unsigned(point.x() * int(session_.width()) / area.width()),
                     unsigned(point.y() * int(session_.touch_height()) / area.height()), !begin);
        if (begin)
            pressed_at_ = session_.board().cpu().cycles;
    }

  protected:
    void mousePressEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton)
            input(e->position().toPoint(), true);
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if (e->buttons() & Qt::LeftButton)
            input(e->position().toPoint(), false);
    }
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton) {
            pending_up_ = session_.board().digitizer().state().down;
            flush_pen();
        }
    }
    bool event(QEvent* e) override {
        switch (e->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
            for (const auto& point : static_cast<QTouchEvent*>(e)->points()) {
                if (e->type() == QEvent::TouchBegin && touch_id_ < 0)
                    touch_id_ = point.id();
                if (point.id() != touch_id_)
                    continue;
                if (point.state() == QEventPoint::Released) {
                    pending_up_ = session_.board().digitizer().state().down;
                    touch_id_ = -1;
                    flush_pen();
                } else
                    input(point.position().toPoint(), e->type() == QEvent::TouchBegin);
                break;
            }
            e->accept();
            return true;
        case QEvent::TouchCancel:
        case QEvent::WindowDeactivate:
        case QEvent::UngrabMouse:
            cancel();
            break;
        default:
            break;
        }
        return QWidget::event(e);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(37, 49, 66));
        auto area = panel();
        p.fillRect(area.adjusted(-4, -4, 4, 4), QColor(16, 23, 29));
        if (session_.color()) {
            p.drawImage(area, display_image(session_));
            return;
        }
        p.translate(area.topLeft());
        p.scale(area.width() / 160., area.height() / 270.);
        p.drawImage(QRect(0, 0, 160, 240), lcd(session_.board().panel_frame()));
        p.fillRect(0, 240, 160, 30, QColor(165, 185, 164));
        QFont f = font();
        f.setPixelSize(6);
        f.setBold(true);
        p.setFont(f);
        constexpr std::array labels = {"Set", "Menu", "Main", "Size", "Swap", "Copy", "Esc"};
        p.setPen(QColor(32, 48, 56));
        for (int i = 0; i < 7; ++i) {
            const QRect r(i * 160 / 7, 240, (i + 1) * 160 / 7 - i * 160 / 7, 30);
            if (i)
                p.fillRect(r.x(), 244, 1, 22, QColor(132, 153, 139));
            p.drawText(r, Qt::AlignCenter, QString::fromLatin1(labels[std::size_t(i)]));
        }
    }
};
// The modal dialog pauses normal dispatch. The LCD and window can still repaint
// from the original session while a private copy runs the firmware's USB IRQs.
class FlashDialog final : public QDialog {
    ClassPadSession& session_;
    QTreeWidget tree_;
    QLabel path_, free_;
    QPushButton back_{ui("Back")}, refresh_{ui("Refresh")}, import_{ui("Import…")},
        export_{ui("Export…")}, close_{ui("Close")};
    std::string directory_;
    template <class F> auto transact(const QString& label, F operation) {
        QProgressDialog progress(label, ui("Cancel"), 0, 0, this);
        progress.setWindowTitle(ui("USB Flash"));
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(0);
        progress.setAutoClose(false);
        std::atomic_bool stop{false};
        auto candidate = session_.fork();
        auto task = std::async(std::launch::async, [&] { return operation(candidate, &stop); });
        QTimer poll;
        connect(&poll, &QTimer::timeout, &progress, [&] {
            if (task.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
                progress.accept();
        });
        poll.start(30);
        if (progress.exec() != QDialog::Accepted) {
            stop = true;
            task.wait();
            throw Fault("Storage operation cancelled");
        }
        auto result = task.get();
        session_ = std::move(candidate);
        return result;
    }
    template <class F> void attempt(F action) {
        try {
            action();
        } catch (const std::exception& error) {
            QMessageBox::warning(this, ui("Error"), localized_error(error.what()));
        }
    }
    void show_catalog(const FlashCatalog& catalog) {
        path_.setText(QStringLiteral("/") + QString::fromStdString(directory_));
        back_.setEnabled(!directory_.empty());
        tree_.clear();
        export_.setEnabled(false);
        free_.setText(ui("Free: %1 KiB").arg(catalog.free_bytes / 1024));
        for (const auto& item : catalog.entries) {
            auto* row = new QTreeWidgetItem(&tree_);
            row->setText(0, QString::fromStdU16String(item.display_name));
            row->setData(0, Qt::UserRole + 1, QString::fromStdString(item.name));
            if (row->text(0) != QString::fromStdString(item.name))
                row->setToolTip(0, QString::fromStdString(item.name));
            row->setText(1, item.folder ? ui("Folder")
                                        : QLocale().toString(item.size) + QStringLiteral(" B"));
            row->setData(0, Qt::UserRole, item.folder);
            row->setIcon(
                0, style()->standardIcon(item.folder ? QStyle::SP_DirIcon : QStyle::SP_FileIcon));
        }
    }
    std::string child(const QTreeWidgetItem& row) const {
        return (directory_.empty() ? std::string{} : directory_ + "/") +
               row.data(0, Qt::UserRole + 1).toString().toStdString();
    }

  public:
    FlashDialog(QWidget* parent, ClassPadSession& session) : QDialog(parent), session_(session) {
        setWindowTitle(ui("Storage") + QStringLiteral(" — ") + ui("USB Flash"));
        resize(500, 400);
        auto* column = new QVBoxLayout(this);
        auto* location = new QHBoxLayout;
        auto* buttons = new QHBoxLayout;
        location->addWidget(&back_);
        location->addWidget(&path_, 1);
        location->addWidget(&refresh_);
        path_.setTextFormat(Qt::PlainText);
        path_.setWordWrap(true);
        tree_.setObjectName(QStringLiteral("classpad-storage-tree"));
        tree_.setHeaderLabels({ui("Name"), ui("Size")});
        tree_.setRootIsDecorated(false);
        tree_.setColumnWidth(0, 290);
        tree_.setAlternatingRowColors(true);
        buttons->addWidget(&free_, 1);
        for (auto* b : {&import_, &export_, &close_})
            buttons->addWidget(b);
        column->addLayout(location);
        column->addWidget(&tree_, 1);
        column->addLayout(buttons);
        connect(&back_, &QPushButton::clicked, this, [this] {
            const auto slash = directory_.rfind('/');
            attempt([&] { navigate(slash == directory_.npos ? "" : directory_.substr(0, slash)); });
        });
        connect(&refresh_, &QPushButton::clicked, this,
                [this] { attempt([this] { navigate(directory_); }); });
        connect(&tree_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* row) {
            export_.setEnabled(row && !row->data(0, Qt::UserRole).toBool());
        });
        connect(&tree_, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* row) {
            if (row->data(0, Qt::UserRole).toBool())
                attempt([&] { navigate(child(*row)); });
            else
                export_.click();
        });
        connect(&close_, &QPushButton::clicked, this, &QDialog::accept);
        connect(&import_, &QPushButton::clicked, this, [this] {
            auto names = QFileDialog::getOpenFileNames(this, ui("Import files"));
            if (names.empty())
                return;
            if (names.size() > 16) {
                QMessageBox::warning(this, ui("Error"), ui("Select at most 16 files"));
                return;
            }
            if (QMessageBox::question(this, ui("Import files"),
                                      ui("Import via USB? Existing files are preserved.")) !=
                QMessageBox::Yes)
                return;
            attempt([&] {
                std::vector<StorageFile> files;
                qint64 remaining = ClassPadSession::flash_bytes;
                for (const auto& name : names) {
                    auto bytes = load_bytes(name, remaining);
                    remaining -= qint64(bytes.size());
                    files.push_back({QFileInfo(name).fileName().toStdString(), std::move(bytes)});
                }
                import_files(files);
            });
        });
        connect(&export_, &QPushButton::clicked, this, [this] {
            const auto* row = tree_.currentItem();
            if (!row || row->data(0, Qt::UserRole).toBool())
                return;
            const auto path = child(*row);
            const auto name = QFileDialog::getSaveFileName(this, ui("Export file"), row->text(0));
            if (!name.isEmpty())
                attempt([&] { write_new(name, export_file(path)); });
        });
    }
    void navigate(const std::string& path) {
        auto catalog = transact(ui("Reading storage…"),
                                [&](ClassPadSession& copy, const std::atomic_bool* stop) {
                                    return copy.storage_list(path, stop);
                                });
        directory_ = path;
        show_catalog(catalog);
    }
    void import_files(std::span<const StorageFile> files) {
        show_catalog(
            transact(ui("Importing…"), [&](ClassPadSession& copy, const std::atomic_bool* stop) {
                return copy.storage_import(files, directory_, stop);
            }));
    }
    std::vector<u8> export_file(const std::string& path) {
        return transact(ui("Exporting…"), [&](ClassPadSession& copy, const std::atomic_bool* stop) {
            return copy.storage_export(path, stop);
        });
    }
};

class Window final : public QMainWindow {
    QTimer timer_;
    QElapsedTimer clock_, paint_;
    QPlainTextEdit* registers_;
    QAction* run_;

  public:
    ClassPadSession session;
    Panel* panel;
    ~Window() override {
        timer_.stop();
        // The panel borrows the session. Destroy it before QWidget tears down focus.
        delete takeCentralWidget();
    }
    explicit Window(const QString& path, const QString& model = {})
        : session(load_bytes(path, ClassPadSession::color_flash_bytes), model.toStdString()),
          panel(new Panel(session)) {
        setWindowTitle(QStringLiteral("%1  ·  %2  —  Emu98")
                           .arg(QString::fromStdString(std::string(session.board().info().name)),
                                QFileInfo(path).fileName()));
        auto* body = new QWidget;
        auto* column = new QVBoxLayout(body);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(0);
        column->addWidget(panel, 1);
        column->addWidget(keypad());
        setCentralWidget(body);
        auto* file = menuBar()->addMenu(ui("&File"));
        auto* tools = addToolBar(ui("Debug"));
        tools->setMovable(false);
        run_ = tools->addAction(ui("Run"));
        run_->setShortcut(QKeySequence(QStringLiteral("Ctrl+P")));
        connect(run_, &QAction::triggered, this, [this] { running(!timer_.isActive()); });
        auto* step = tools->addAction(ui("Step"));
        step->setShortcut(QKeySequence(QStringLiteral("Ctrl+T")));
        connect(step, &QAction::triggered, this, [this] {
            running(false);
            guard([this] { session.step(); });
        });
        tools->addAction(ui("Reset"), this, [this] {
            running(false);
            if (QMessageBox::question(
                    this, ui("Reset"),
                    ui("Keep virtual flash, discard volatile RAM, and restart?")) ==
                QMessageBox::Yes)
                guard([this] {
                    clear_inputs();
                    session.cold_restart();
                    running(true);
                });
        });
        auto* dock = new QDockWidget(ui("CPU registers"), this);
        registers_ = new QPlainTextEdit;
        registers_->setReadOnly(true);
        registers_->setMinimumWidth(260);
        dock->setWidget(registers_);
        addDockWidget(Qt::RightDockWidgetArea, dock);
        dock->hide();
        tools->addAction(dock->toggleViewAction());
        auto* usb = menuBar()->addMenu(ui("Virtual &USB"));
        usb->addAction(ui("Connect cable"), this, [this] {
            guard([this] {
                session.usb_connect(true);
                running(true);
            });
        });
        usb->addAction(ui("Identify USB Flash"), this, [this] {
            running(false);
            guard([this] {
                const auto sectors = session.usb_enumerate();
                QMessageBox::information(this, ui("USB Flash"),
                                         ui("%1 sectors of 512 bytes").arg(sectors));
            });
        });
        auto* storage = usb->addAction(ui("Storage…"), this, [this] {
            running(false);
            guard([this] {
                clear_inputs();
                FlashDialog dialog(this, session);
                dialog.navigate("");
                dialog.exec();
            });
        });
        storage->setObjectName(QStringLiteral("classpad-storage-action"));
        storage->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")));
        usb->addAction(ui("Save sector…"), this, [this] {
            running(false);
            bool ok = false;
            const auto sector = QInputDialog::getInt(this, ui("USB Flash"), ui("Sector number"), 0,
                                                     0, 65535, 1, &ok);
            if (!ok)
                return;
            const auto name = QFileDialog::getSaveFileName(
                this, ui("Save sector"), QStringLiteral("sector-%1.bin").arg(sector));
            if (!name.isEmpty())
                guard([&] { write_new(name, session.usb_read(u32(sector))); });
        });
        usb->addAction(ui("Eject USB Flash"), this, [this] {
            guard([this] {
                session.usb_eject();
                running(true);
            });
        });
        usb->addAction(ui("Disconnect cable"), this, [this] {
            guard([this] {
                session.usb_connect(false);
                running(true);
            });
        });
        auto* debug = menuBar()->addMenu(ui("&Debug"));
        debug->addAction(ui("Toggle breakpoint"), this, [this] {
            running(false);
            bool ok = false;
            const auto value = QInputDialog::getText(
                this, ui("Breakpoint"), QStringLiteral("PC (hex)"), QLineEdit::Normal,
                QString::number(session.board().cpu().pc, 16), &ok);
            if (!ok)
                return;
            const auto pc = value.toUInt(&ok, 16);
            if (ok && !(pc & 1)) {
                if (!session.breakpoints.erase(pc))
                    session.breakpoints.insert(pc);
                refresh();
            }
        });
        file->addAction(ui("Save &screenshot…"), this, [this] {
            const auto name = QFileDialog::getSaveFileName(
                this, ui("Save LCD screenshot"), QStringLiteral("ClassPad.png"), ui("PNG (*.png)"));
            if (!name.isEmpty())
                guard([&] {
                    QBuffer buffer;
                    if (!buffer.open(QIODevice::WriteOnly) ||
                        !display_image(session).save(&buffer, "PNG"))
                        throw Fault("PNG encoding failed");
                    write_new(name, {reinterpret_cast<const u8*>(buffer.data().constData()),
                                     std::size_t(buffer.size())});
                });
        });
        file->addAction(ui("Export &flash…"), this, [this] {
            running(false);
            const auto name = QFileDialog::getSaveFileName(
                this, ui("Export &flash…"), QStringLiteral("ClassPad.bin"),
                ui("Flash (*.bin *.BIN);;All files (*)"));
            if (!name.isEmpty())
                guard([&] { write_new(name, session.board().flash_image()); });
        });
        file->addAction(ui("Save &state…"), this, [this] {
            running(false);
            const auto name = QFileDialog::getSaveFileName(this, ui("Save new calculator state"),
                                                           {}, ui("Emu98 state (*.e98state)"));
            if (!name.isEmpty())
                guard([&] { write_new(name, session.snapshot()); });
        });
        file->addAction(ui("&Load state…"), this, [this] {
            running(false);
            const auto name = QFileDialog::getOpenFileName(this, ui("Restore calculator state"), {},
                                                           ui("Emu98 state (*.e98state)"));
            if (!name.isEmpty())
                guard([&] {
                    session.restore(load_bytes(name, 16 * 1024 * 1024));
                    clear_inputs();
                });
        });
        file->addAction(ui("&Close window"), this, &QWidget::close);
        resize(372, 870);
        connect(&timer_, &QTimer::timeout, this, [this] {
            const auto budget = std::clamp<qint64>(clock_.restart() * 30000, 30000, 300000);
            guard([&] {
                session.run(u64(budget));
                panel->flush_pen();
                drive_keys();
                if (session.breakpoints.contains(session.board().cpu().pc))
                    running(false);
            });
        });
        paint_.start();
        refresh();
    }
    QWidget* keypad() {
        auto* pad = new QWidget;
        pad->setObjectName("ClassPadKeys");
        pad->setStyleSheet(QStringLiteral(
            "#ClassPadKeys {background:#253142;} "
            "QPushButton {color:#eff4fa; background:#465870; border:1px solid #151e2b;"
            "border-top-color:#60738a; border-radius:7px; padding:4px 1px; font-weight:600;}"
            "QPushButton[number=true]{background:#e4e8ec;color:#24354c;}"
            "QPushButton[accent=true]{background:#30689c;}"
            "QPushButton:pressed{background:#7399b6;color:white;}"));
        auto* layout = new QGridLayout(pad);
        layout->setContentsMargins(12, 0, 12, 10);
        layout->setSpacing(4);
        const auto add = [&](int row, int column, int span, const char* name,
                             const QString& label) {
            auto* button = new QPushButton(label);
            button->setObjectName(QStringLiteral("key-") + QString::fromLatin1(name));
            button->setFocusPolicy(Qt::NoFocus);
            button->setMinimumHeight(26);
            button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            button->setProperty("number", row >= 3 && column >= 6 && column < 24);
            button->setProperty("accent", std::string_view(name) == "EXE" ||
                                              std::string_view(name) == "KEYBOARD");
            layout->addWidget(button, row, column, 1, span);
            connect(button, &QPushButton::pressed, this, [this, name] { press_key(name); });
            connect(button, &QPushButton::released, this, [this, name] { release_key(name); });
        };
        add(0, 0, 9, "KEYBOARD", "Keyboard");
        if (session.color()) {
            add(1, 0, 9, "SHIFT", "Shift");
            add(0, 21, 9, "DEL", QStringLiteral("← Del"));
        } else {
            add(1, 0, 9, "DEL", "Del");
            add(0, 21, 9, "ON/OFF", "ON/OFF");
        }
        add(1, 21, 9, "CLEAR", "Clear");
        add(0, 9, 4, "LEFT", QStringLiteral("←"));
        add(0, 13, 4, "UP", QStringLiteral("↑"));
        add(0, 17, 4, "RIGHT", QStringLiteral("→"));
        add(1, 13, 4, "DOWN", QStringLiteral("↓"));
        constexpr std::array math = {"=", "x", "y", "z", "^", "/"};
        for (int i = 0; i < 6; ++i) {
            auto* name = math[std::size_t(i)];
            add(2, i * 5, 5, name, i == 5 ? QStringLiteral("÷") : QString::fromLatin1(name));
        }
        constexpr std::array lower = {"(", "7", "8", "9", "*", ")",   "4", "5", "6",   "-",
                                      ",", "1", "2", "3", "+", "NEG", "0", ".", "EXP", "EXE"};
        for (int i = 0; i < 20; ++i) {
            auto* name = lower[std::size_t(i)];
            add(3 + i / 5, (i % 5) * 6, 6, name,
                i == 4    ? QStringLiteral("×")
                : i == 15 ? QStringLiteral("(−)")
                          : QString::fromLatin1(name));
        }
        for (int i = 0; i < 30; ++i)
            layout->setColumnStretch(i, 1);
        return pad;
    }
    struct Held {
        u64 since;
        bool released;
    };
    std::map<std::string, Held> held_;
    void press_key(const std::string& name) {
        if (held_.contains(name))
            return;
        session.key(name, "down");
        held_[name] = {session.board().cpu().cycles, false};
    }
    void release_key(const std::string& name) {
        if (auto it = held_.find(name); it != held_.end())
            it->second.released = true;
    }
    void drive_keys() {
        std::erase_if(held_, [this](const auto& entry) {
            if (!entry.second.released ||
                session.board().cpu().cycles - entry.second.since < 1800000)
                return false;
            session.key(entry.first, "up");
            return true;
        });
    }
    void clear_inputs() {
        panel->cancel();
        held_.clear();
        session.release_all();
    }
    std::string host_key(const QKeyEvent& e) const {
        if (e.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))
            return {};
        switch (e.key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            return "EXE";
        case Qt::Key_Delete:
        case Qt::Key_Backspace:
            return "DEL";
        case Qt::Key_Escape:
            return "CLEAR";
        case Qt::Key_Home:
            return session.color() ? "" : "MENU";
        case Qt::Key_F2:
            return session.color() ? "SHIFT" : "";
        case Qt::Key_F1:
            return "KEYBOARD";
        case Qt::Key_Left:
            return "LEFT";
        case Qt::Key_Right:
            return "RIGHT";
        case Qt::Key_Up:
            return "UP";
        case Qt::Key_Down:
            return "DOWN";
        case Qt::Key_E:
            return "EXP";
        default:
            break;
        }
        auto name = e.text().toLower().toStdString();
        if (name.size() == 1 &&
            std::string_view("0123456789xyz.,()+-*/^=").find(name[0]) != std::string_view::npos)
            return name;
        return {};
    }
    void keyPressEvent(QKeyEvent* e) override {
        auto name = host_key(*e);
        if (name.empty())
            QMainWindow::keyPressEvent(e);
        else if (!e->isAutoRepeat())
            press_key(name);
    }
    void keyReleaseEvent(QKeyEvent* e) override {
        auto name = host_key(*e);
        if (name.empty())
            QMainWindow::keyReleaseEvent(e);
        else if (!e->isAutoRepeat())
            release_key(name);
    }
    void changeEvent(QEvent* e) override {
        if (e->type() == QEvent::ActivationChange && !isActiveWindow())
            clear_inputs();
        QMainWindow::changeEvent(e);
    }
    void running(bool on) {
        if (on) {
            clock_.start();
            timer_.start(2);
        } else
            timer_.stop();
        run_->setText(on ? ui("Pause") : ui("Run"));
        refresh();
    }
    template <class F> void guard(F f) {
        try {
            f();
            if (!timer_.isActive() || paint_.elapsed() >= 33)
                refresh();
        } catch (const std::exception& error) {
            running(false);
            QMessageBox::warning(this, ui("Error"), localized_error(error.what()));
        }
    }
    void refresh() {
        paint_.restart();
        panel->update();
        const auto& cpu = session.board().cpu();
        statusBar()->showMessage(QStringLiteral("%1     PC  %2     %3")
                                     .arg(timer_.isActive() ? ui("Running") : ui("Paused"))
                                     .arg(cpu.pc, 8, 16, QChar('0'))
                                     .arg(cpu.cycles));
        if (registers_->isVisible()) {
            QString text;
            for (unsigned i = 0; i < 16; ++i)
                text += QStringLiteral("R%1    %2\n").arg(i).arg(cpu.r[i], 8, 16, QChar('0'));
            text += QStringLiteral("SR    %1\nPR    %2\n\n")
                        .arg(cpu.sr, 8, 16, QChar('0'))
                        .arg(cpu.pr, 8, 16, QChar('0'));
            for (unsigned i = 0; i < 8; ++i) {
                const auto pc = cpu.pc + 2 * i;
                try {
                    auto bytes = session.board().inspect(pc, 2);
                    text += QStringLiteral("%1%2   %3\n")
                                .arg(session.breakpoints.contains(pc) ? "*" : " ")
                                .arg(pc, 8, 16, QChar('0'))
                                .arg(QString::fromStdString(
                                    disassemble_sh(pc, u16(bytes[0] << 8 | bytes[1]))));
                } catch (const Fault&) {
                    break;
                }
            }
            registers_->setPlainText(text);
        }
    }
};
} // namespace
bool is_classpad_size(const QString& path) {
    return ClassPadSession::image_size(u64(QFileInfo(path).size()));
}
void open_classpad(const QString& path, const QString& model) {
    auto* window = new Window(path, model);
    window->setAttribute(Qt::WA_DeleteOnClose);
    window->show();
    window->running(true);
}
int test_classpad(const QString& path, const QString& capture, bool storage) {
    Window window(path);
    window.show();
    QApplication::processEvents();
    auto& session = window.session;
    auto* panel = window.panel;
    const auto tap = [&](u64 when, int x, int y) {
        session.run(when - session.board().cpu().cycles);
        auto area = panel->panel();
        const int w = int(session.width()), h = int(session.touch_height());
        QPointF pos = area.topLeft() +
                      QPoint((x * area.width() + w - 1) / w, (y * area.height() + h - 1) / h);
        QMouseEvent press(QEvent::MouseButtonPress, pos, pos, Qt::LeftButton, Qt::LeftButton,
                          Qt::NoModifier);
        QApplication::sendEvent(panel, &press);
        session.run(3600000);
        QMouseEvent up(QEvent::MouseButtonRelease, pos, pos, Qt::LeftButton, Qt::NoButton,
                       Qt::NoModifier);
        QApplication::sendEvent(panel, &up);
    };
    if (session.color()) {
        if (storage)
            throw Fault("ClassPad II USB test is unavailable");
        session.run(23800000);
        auto rgb = session.board().color_panel().rgb();
        const auto image = display_image(session);
        if (image.size() != QSize(320, 528) || session.board().cpu().exceptions ||
            session.board().cpu().illegal || session.board().panel_writes() != 798720 ||
            std::ranges::all_of(rgb, [&](u8 v) { return v == rgb.front(); }))
            throw Fault("ClassPad II startup display check failed");
        session.run(1115000000 - session.board().cpu().cycles);
        if (session.board().cpu().illegal || session.board().cpu().exceptions ||
            session.board().nor_erases() != 303 || session.board().panel_writes() <= 3363840)
            throw Fault("ClassPad II storage initialization failed");
        // Exercise the actual Qt pointer path through the four dialogs.
        for (QPoint point : {QPoint(55, 332), QPoint(55, 233), QPoint(158, 233), QPoint(55, 357)}) {
            tap(session.board().cpu().cycles, point.x(), point.y());
            session.run(44400000);
        }
        session.run(50000000);
        if (session.board().cpu().illegal || session.board().cpu().exceptions ||
            sha256(session.board().color_panel().rgb()) !=
                "77c62da9deab1ddeb3de4171a4d5e5e4a14f72ab075f0ab94289ed8007b3744f")
            throw Fault("ClassPad II menu after touch setup");
        window.refresh();
        panel->repaint();
        QApplication::processEvents();
        if (!capture.isEmpty() && !window.grab().save(capture))
            throw Fault("Qt capture failed");
        return 0;
    }
    tap(516500000, 19, 11);
    tap(525500000, 148, 29);
    tap(534500000, 11, 210);
    tap(543500000, 140, 228);
    tap(667100000, 55, 119);
    tap(695700000, 55, 169);
    tap(724300000, 55, 123);
    tap(762900000, 79, 119);
    tap(811500000, 55, 169);
    tap(875100000, 34, 38);
    if (storage) {
        session.run(913700000 - session.board().cpu().cycles);
        session.usb_connect(true);
        session.run(45000000);
        tap(958700000, 75, 104);
        session.run(60400000);
        window.refresh();
        if (!window.findChild<QAction*>(QStringLiteral("classpad-storage-action")))
            throw Fault("Missing USB Flash browser");
        FlashDialog dialog(&window, session);
        dialog.show();
        dialog.navigate("");
        auto* tree = dialog.findChild<QTreeWidget*>(QStringLiteral("classpad-storage-tree"));
        if (!tree || tree->topLevelItemCount() != 1 ||
            !tree->topLevelItem(0)->data(0, Qt::UserRole).toBool())
            throw Fault("Missing ClassPad USB Flash directory");
        auto sub = tree->topLevelItem(0)->text(0).toStdString();
        if (sub != "AutoImport")
            throw Fault("ClassPad long directory name");
        dialog.navigate(sub);
        if (tree->topLevelItemCount())
            throw Fault("Unexpected ClassPad USB Flash contents");
        dialog.navigate("");
        std::vector<StorageFile> batch{{"CHECK.TXT", {'E', '9', '8'}},
                                       {"MULTI.BIN", std::vector<u8>(8291)}};
        for (unsigned i = 0; i < batch.back().data.size(); ++i)
            batch.back().data[i] = u8(i * 7 + 13);
        dialog.import_files(batch);
        if (tree->topLevelItemCount() != 3 || dialog.export_file("MULTI.BIN") != batch.back().data)
            throw Fault("ClassPad USB Flash browser transfer failed");
        tree->setCurrentItem(tree->topLevelItem(2));
        QApplication::processEvents();
        if (!capture.isEmpty() && !dialog.grab().save(capture))
            throw Fault("Qt capture failed");
        dialog.close();
        session.usb_eject();
        session.run(50000000);
        session.usb_connect(false);
        session.run(25000000);
        if (session.board().cpu().illegal || session.board().cpu().exceptions ||
            session.board().usb_ready())
            throw Fault("USB Flash browser eject failed");
        return 0;
    }
    tap(913700000, 12, 254);
    tap(932300000, 45, 138);
    tap(955900000, 110, 195);
    tap(964900000, 140, 195);
    tap(973900000, 124, 195);
    tap(982900000, 148, 221);
    session.run(999300000 - session.board().cpu().cycles);
    window.refresh();
    QApplication::processEvents();
    if (!capture.isEmpty() && !window.grab().save(capture))
        throw Fault("Qt capture failed");
    const auto frame = session.board().panel_frame();
    if (sha256(frame.bytes) != "0d224ce7a54e0aaafc6941f802a22e90a73fc8d2c17e813b8d7ec892c32e2538" ||
        session.board().cpu().illegal || session.board().cpu().exceptions)
        throw Fault("ClassPad Qt calculation failed");
    return 0;
}
} // namespace emu98::desktop
