#include "manual.hpp"
#include "localization.hpp"

#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QHelpEngineCore>
#include <QLineEdit>
#include <QShortcut>
#include <QStyle>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QToolButton>
#include <QVBoxLayout>

namespace emu98::desktop {
namespace {
// The collection is a writable Qt Help index. Keep it out of the read-only
// installation directory. The shipped, compressed documentation never changes.
QByteArray page(const QString& language) {
    QTemporaryDir scratch;
    if (!scratch.isValid())
        return {};
    QHelpEngineCore help(scratch.filePath(QStringLiteral("manual.qhc")));
    help.setReadOnly(false);
    const auto file = QCoreApplication::applicationDirPath() + QStringLiteral("/data/manual.qch");
    if (!help.setupData() || !help.registerDocumentation(file))
        return {};
    const auto name =
        language == QStringLiteral("zh_CN") ? QStringLiteral("zh_CN") : QStringLiteral("en");
    return help.fileData(QUrl(QStringLiteral("qthelp://org.emu98.manual/guide/%1.html").arg(name)));
}
class Manual final : public QDialog {
  public:
    explicit Manual(QWidget* parent) : QDialog(parent, Qt::Window) {
        setObjectName(QStringLiteral("user-manual-dialog"));
        setAttribute(Qt::WA_DeleteOnClose);
        resize(710, 565);
        auto* layout = new QVBoxLayout(this);
        auto* row = new QHBoxLayout;
        search = new QLineEdit(this);
        search->setClearButtonEnabled(true);
        row->addWidget(search);
        previous = new QToolButton(this);
        next = new QToolButton(this);
        previous->setIcon(style()->standardIcon(QStyle::SP_ArrowUp));
        next->setIcon(style()->standardIcon(QStyle::SP_ArrowDown));
        row->addWidget(previous);
        row->addWidget(next);
        layout->addLayout(row);
        reader = new QTextBrowser(this);
        reader->setObjectName(QStringLiteral("manual-page"));
        reader->setFrameStyle(QFrame::NoFrame);
        reader->setOpenLinks(false);
        reader->document()->setDocumentMargin(22);
        layout->addWidget(reader);
        connect(new QShortcut(QKeySequence::Find, this), &QShortcut::activated, this, [this] {
            search->setFocus();
            search->selectAll();
        });
        connect(search, &QLineEdit::returnPressed, this, [this] { find(false); });
        connect(next, &QToolButton::clicked, this, [this] { find(false); });
        connect(previous, &QToolButton::clicked, this, [this] { find(true); });
        reload();
        reader->setFocus();
    }

  private:
    QLineEdit* search;
    QToolButton *previous, *next;
    QTextBrowser* reader;
    void find(bool reverse) {
        if (search->text().isEmpty())
            return;
        const auto flags = reverse ? QTextDocument::FindBackward : QTextDocument::FindFlags{};
        if (!reader->find(search->text(), flags)) {
            reader->moveCursor(reverse ? QTextCursor::End : QTextCursor::Start);
            reader->find(search->text(), flags);
        }
    }
    void reload() {
        setWindowTitle(ui("User manual") + QStringLiteral(" - Emu98"));
        search->setPlaceholderText(ui("Find on page"));
        previous->setToolTip(ui("Previous match"));
        next->setToolTip(ui("Next match"));
        const auto html = page(active_language());
        if (html.isEmpty())
            reader->setPlainText(ui("The user manual could not be loaded."));
        else
            reader->setHtml(QString::fromUtf8(html));
    }
    void changeEvent(QEvent* event) override {
        QDialog::changeEvent(event);
        if (event->type() == QEvent::LanguageChange)
            reload();
    }
};
} // namespace

void show_manual(QWidget* parent) {
    auto* dialog = parent->findChild<QDialog*>(QStringLiteral("user-manual-dialog"));
    if (!dialog)
        dialog = new Manual(parent);
    dialog->showNormal();
    dialog->raise();
    dialog->activateWindow();
}
} // namespace emu98::desktop
