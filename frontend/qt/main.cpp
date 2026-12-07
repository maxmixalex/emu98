#include "emu98/machine.hpp"

#include <QAction>
#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <memory>
#include <utility>

using namespace emu98;
namespace {
std::unique_ptr<Machine> open_image(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() != gii_sh4a.flash_bytes)
        throw Fault("Expected a readable 4 MiB flash dump");
    const auto bytes = file.readAll();
    if (bytes.size() != gii_sh4a.flash_bytes)
        throw Fault("Incomplete flash read");
    return std::make_unique<Machine>(
        std::span(reinterpret_cast<const u8*>(bytes.constData()), std::size_t(bytes.size())));
}

class Screen final : public QWidget {
  public:
    explicit Screen(QWidget* parent = nullptr)
        : QWidget(parent), image_(128, 64, QImage::Format_RGB32) {
        setMinimumSize(256, 128);
        image_.fill(qRgb(211, 220, 196));
    }
    void present(std::span<const u8, 1024> frame) {
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 128; ++x)
                image_.setPixel(x, y,
                                (frame[std::size_t(y * 16 + x / 8)] & (128u >> (x % 8)))
                                    ? qRgb(22, 30, 22)
                                    : qRgb(211, 220, 196));
        update();
    }
    const QImage& image() const {
        return image_;
    }

  protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.fillRect(rect(), palette().window());
        const auto size = image_.size().scaled(this->size(), Qt::KeepAspectRatio);
        const QRect target(QPoint((width() - size.width()) / 2, (height() - size.height()) / 2),
                           size);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter.drawImage(target, image_);
    }

  private:
    QImage image_;
};

class CalculatorWindow final : public QMainWindow {
  public:
    explicit CalculatorWindow(std::unique_ptr<Machine> machine) : machine_(std::move(machine)) {
        setWindowTitle("Emu98 — SH4A preview");
        auto* root = new QWidget(this);
        auto* layout = new QVBoxLayout(root);
        screen_ = new Screen(root);
        layout->addWidget(screen_, 1);
        auto* keys = new QGridLayout;
        layout->addLayout(keys);
        const char* names[] = {
            "F1",   "F2",   "F3",   "F4",  "F5",     "F6",    "SHIFT", "ALPHA", "OPTN", "VARS",
            "MENU", "EXIT", "LEFT", "UP",  "DOWN",   "RIGHT", "DEL",   "AC/ON", "XTT",  "LOG",
            "LN",   "SIN",  "COS",  "TAN", "FRAC",   "FD",    "(",     ")",     ",",    "STORE",
            "7",    "8",    "9",    "/",   "SQUARE", "^",     "4",     "5",     "6",    "*",
            "-",    "+",    "1",    "2",   "3",      "EXP",   "NEG",   "EXE",   "0",    "."};
        for (int i = 0; i < int(std::size(names)); ++i) {
            auto* button = new QPushButton(QString::fromLatin1(names[i]), root);
            button->setObjectName(QStringLiteral("key-") + QString::fromLatin1(names[i]));
            button->setFocusPolicy(Qt::NoFocus);
            keys->addWidget(button, i / 6, i % 6);
            const std::string name = names[i];
            connect(button, &QPushButton::clicked, this, [this, name] { tap(name); });
        }
        setCentralWidget(root);
        resize(460, 560);
        auto* file = menuBar()->addMenu(tr("&File"));
        file->addAction(tr("Open flash backup…"), this, [this] { open(); });
        file->addAction(tr("Save virtual flash copy…"), this, [this] { save_flash(); });
        file->addAction(tr("Save LCD screenshot…"), this, [this] { save_screen(); });
        file->addAction(tr("Quit"), this, [this] { close(); });
        auto* emulation = menuBar()->addMenu(tr("&Emulation"));
        pause_ =
            emulation->addAction(tr("Pause"), this, [this] { set_running(!timer_.isActive()); });
        pause_->setCheckable(true);
        emulation->addAction(tr("Cold restart"), this, [this] {
            guarded([this] {
                machine_ = machine_->cold_restart();
                refresh();
            });
        });
        connect(&timer_, &QTimer::timeout, this, [this] { guarded([this] { advance(480'000); }); });
        set_running(false);
    }
    void set_running(bool running) {
        if (running)
            timer_.start(16);
        else
            timer_.stop();
        pause_->setChecked(!running);
        refresh();
    }
    void advance(u64 cycles) {
        machine_->run(cycles);
        refresh();
    }
    void refresh() {
        screen_->present(machine_->lcd);
        statusBar()->showMessage(
            QStringLiteral("%1 | cycles: %2")
                .arg(timer_.isActive() ? QStringLiteral("Running") : QStringLiteral("Paused"))
                .arg(qulonglong(machine_->cpu.cycles)));
    }
    Machine& machine() {
        return *machine_;
    }
    const QImage& rendered() const {
        return screen_->image();
    }

  protected:
    void keyPressEvent(QKeyEvent* event) override {
        if (event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
            QMainWindow::keyPressEvent(event);
            return;
        }
        const char* key = nullptr;
        switch (event->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            key = "EXE";
            break;
        case Qt::Key_Escape:
            key = "EXIT";
            break;
        case Qt::Key_Backspace:
        case Qt::Key_Delete:
            key = "DEL";
            break;
        case Qt::Key_Home:
            key = "MENU";
            break;
        case Qt::Key_Left:
            key = "LEFT";
            break;
        case Qt::Key_Right:
            key = "RIGHT";
            break;
        case Qt::Key_Up:
            key = "UP";
            break;
        case Qt::Key_Down:
            key = "DOWN";
            break;
        default:
            break;
        }
        if (key) {
            if (!event->isAutoRepeat())
                tap(key);
            event->accept();
            return;
        }
        if (event->key() >= Qt::Key_F1 && event->key() <= Qt::Key_F6) {
            if (!event->isAutoRepeat())
                tap("F" + std::to_string(event->key() - Qt::Key_F1 + 1));
            event->accept();
            return;
        }
        const auto value = event->text().toLatin1();
        if (value.size() == 1 &&
            std::string_view("0123456789.+-*/^(),").find(value[0]) != std::string_view::npos) {
            if (!event->isAutoRepeat())
                tap(std::string(1, value[0]));
            event->accept();
            return;
        }
        QMainWindow::keyPressEvent(event);
    }

  private:
    std::unique_ptr<Machine> machine_;
    Screen* screen_ = nullptr;
    QAction* pause_ = nullptr;
    QTimer timer_;
    template <typename F> void guarded(F&& fn) {
        try {
            fn();
        } catch (const std::exception& e) {
            set_running(false);
            statusBar()->showMessage(QString::fromUtf8(e.what()));
        }
    }
    void tap(std::string_view key) {
        guarded([&] { machine_->key(key); });
    }
    void open() {
        const bool running = timer_.isActive();
        set_running(false);
        const auto path = QFileDialog::getOpenFileName(this, tr("Open owned flash backup"), {},
                                                       tr("Flash (*.bin *.BIN);;All files (*)"));
        if (path.isEmpty()) {
            set_running(running);
            return;
        }
        try {
            auto replacement = open_image(path);
            machine_ = std::move(replacement);
            set_running(running);
        } catch (const std::exception& e) {
            QMessageBox::critical(this, tr("Emu98"), QString::fromUtf8(e.what()));
            set_running(running);
        }
    }
    void save_flash() {
        const bool running = timer_.isActive();
        set_running(false);
        const auto path = QFileDialog::getSaveFileName(this, tr("Save virtual flash copy"), {},
                                                       tr("Flash (*.bin)"));
        if (!path.isEmpty())
            guarded([&] {
                QFile file(path);
                const auto data = machine_->flash_image();
                if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
                    throw Fault(
                        "Cannot create new flash file (existing files are never overwritten)");
                if (file.write(reinterpret_cast<const char*>(data.data()), qint64(data.size())) !=
                        qint64(data.size()) ||
                    !file.flush())
                    throw Fault("Flash copy write failed");
            });
        if (running)
            set_running(true);
    }
    void save_screen() {
        const auto path =
            QFileDialog::getSaveFileName(this, tr("Save LCD screenshot"), {}, tr("PNG (*.png)"));
        if (!path.isEmpty())
            guarded([&] {
                QFile file(path);
                if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
                    !screen_->image().save(&file, "PNG"))
                    throw Fault("Cannot create new PNG file");
            });
    }
};

void require(bool value, const char* message) {
    if (!value)
        throw Fault(message);
}
int self_test(QApplication& app, const QString& private_rom = {}) {
    std::unique_ptr<Machine> machine;
    if (private_rom.isEmpty()) {
        std::vector<u8> rom(gii_sh4a.flash_bytes, 0xff);
        std::copy_n("CASIOWIN", 8, rom.begin() + 0x10000);
        rom[0] = 0xaf;
        rom[1] = 0xfe;
        rom[2] = 0;
        rom[3] = 9;
        machine = std::make_unique<Machine>(rom);
    } else {
        machine = open_image(private_rom);
        require(sha256(machine->flash_image()) ==
                    "d1b3380c6b6df5952646df3e96861dd76f361e8eea36a16d5c2a0c5465cdd9ac",
                "wrong private regression ROM");
    }
    CalculatorWindow window(std::move(machine));
    window.show();
    app.processEvents();
    if (private_rom.isEmpty()) {
        auto& m = window.machine();
        m.write(0xb4000000, 1, 4);
        m.write(0xb4010000, 1, 0x80);
        m.write(0xb4010000, 1, 0);
        m.write(0xb4000000, 1, 7);
        m.write(0xb4010000, 1, 0x80);
        window.refresh();
        require(window.rendered().pixel(0, 0) == qRgb(22, 30, 22) &&
                    window.rendered().pixel(1, 0) == qRgb(211, 220, 196),
                "LCD pixel conversion failed");
        auto* button = window.findChild<QPushButton*>(QStringLiteral("key-EXE"));
        require(button != nullptr, "EXE button absent");
        button->click();
        window.advance(1);
        require(m.read(0xa44b0000, 2) == (1u << 10), "button did not reach guest key matrix");
        m.key("", "release-all");
        require(m.read(0xa44b0000, 2) == 0, "key release failed");
        // Key event travels through the actual window event handler.
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(&window, &press);
        window.advance(6'000'000);
        require(m.cpu.illegal == 0, "synthetic GUI run failed");
    } else {
        window.advance(25'000'000);
        require(sha256(window.machine().lcd) ==
                    "6f2ff20f393a3e2914a94b433a64e56b7f1e9ac7c397c959a45038b35dad2c77",
                "GUI native menu mismatch");
        for (const auto* key : {"EXE", "2", "+", "3", "EXE"}) {
            auto* button =
                window.findChild<QPushButton*>(QStringLiteral("key-") + QString::fromLatin1(key));
            require(button != nullptr, "native GUI button missing");
            button->click();
            window.advance(12'000'000);
        }
        require(sha256(window.machine().lcd) ==
                    "7e8f86f0e8727b107f12d44c5b40e8313344c2166618db06ced7e6b53d0b9998",
                "GUI native calculation mismatch");
    }
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 128; ++x)
            require(window.rendered().pixel(x, y) ==
                        ((window.machine().lcd[y * 16 + x / 8] & (128u >> (x % 8)))
                             ? qRgb(22, 30, 22)
                             : qRgb(211, 220, 196)),
                    "GUI frame mismatch");
    window.set_running(false);
    window.close();
    app.processEvents();
    std::cout << "Qt offscreen frontend self-test passed\n";
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    try {
        const auto args = app.arguments();
        if (args.size() == 2 && args[1] == "--self-test")
            return self_test(app);
        if (args.size() == 3 && args[1] == "--self-test-rom")
            return self_test(app, args[2]);
        const auto path =
            args.size() > 1
                ? args[1]
                : QFileDialog::getOpenFileName(nullptr, "Open owned full flash dump", {},
                                               "Flash (*.bin *.BIN);;All files (*)");
        if (path.isEmpty())
            return 0;
        CalculatorWindow window(open_image(path));
        window.set_running(true);
        window.show();
        return app.exec();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        if (!app.arguments().contains("--self-test") &&
            !app.arguments().contains("--self-test-rom"))
            QMessageBox::critical(nullptr, "Emu98", QString::fromUtf8(e.what()));
        return 1;
    }
}
