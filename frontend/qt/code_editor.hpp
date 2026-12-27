#pragma once

#include <QCompleter>
#include <QPlainTextEdit>
#include <QStringListModel>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>
#include <memory>

class QLabel;
namespace emu98::desktop {
// Language callbacks receive the real document cursor. Public line numbers
// are one-based, while the fold vector uses QTextBlock's zero-based indexes.
struct CodeHint {
    QString signature;
    QString description;
    QString example;
};
struct CodeLanguage {
    QString comment;
    std::function<bool(const QString&)> opens_block;
    std::function<QStringList(const QTextCursor&)> completions;
    std::function<CodeHint(const QTextCursor&)> hover;
    std::function<int(const QTextCursor&)> definition;
    std::function<QVector<int>(const QStringList&)> folds;
    std::function<void(int)> breakpoint;
    std::function<CodeHint(const QString&)> documentation;
    std::function<bool(QChar)> token;
    Qt::CaseSensitivity sensitivity = Qt::CaseInsensitive;
};

class CodeEditor : public QPlainTextEdit {
  public:
    explicit CodeEditor(QWidget* parent = nullptr);
    void configure(CodeLanguage language);
    void jump(int line);
    void set_diagnostic(int line, const QString& message);
    void set_breakpoints(const QList<int>& lines, int active = 0);
    void fold_all(bool collapse);
    void toggle_fold(int header);
    void toggle_comment();
    void open_external(const QString& suffix);
    void detach_external();
    void refresh_folds();
    CodeHint hint_at(const QTextCursor& cursor) const;
    void go_to_definition();

  protected:
    bool event(QEvent* event) override;
    bool viewportEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* target, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    QWidget gutter_;
    QCompleter& completer() {
        return completion_;
    }

  private:
    CodeLanguage language_;
    QStringListModel options_;
    QCompleter completion_;
    QVector<int> ends_, parents_;
    QList<int> breakpoints_;
    int active_line_ = 0, error_line_ = 0;
    QString diagnostic_;
    bool stale_ = true;
    QLabel* popup_ = nullptr;
    QTimer analysis_, hover_, external_;
    QPoint hover_at_;
    std::unique_ptr<QTemporaryDir> directory_;
    QString external_path_, external_saved_;
    int fold_width() const;
    QColor error_color() const;
    bool foldable(int n) const;
    int parent_header(int n) const;
    static void set_folded(QTextBlock block, bool collapse);
    void fold_current(bool collapse);
    void apply_folds();
    void insert_completion(const QString& completion);
    void resize_gutter();
    void mark_line();
    bool token(QChar c) const;
    void complete(bool manual);
    void show_hint(const CodeHint& info, const QPoint& anchor, bool has_definition);
    void dismiss_hint();
    void show_completion_hint(const QString& keyword);
    void read_external();
};
} // namespace emu98::desktop
