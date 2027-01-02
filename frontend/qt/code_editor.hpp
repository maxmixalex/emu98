#pragma once

#include "editor_tools.hpp"
#include "emu98/debug_tools.hpp"
#include "emu98/program_font.hpp"
#include "language_server.hpp"
#include <QCompleter>
#include <QJsonArray>
#include <QPlainTextEdit>
#include <QStringListModel>
#include <QTemporaryDir>
#include <QTimer>
#include <functional>
#include <memory>

class QToolBar;
class QTextBrowser;
class QLabel;
namespace emu98::desktop {
// Language callbacks receive the real document cursor. Public line numbers
// are one-based, while the fold vector uses QTextBlock's zero-based indexes.
struct CodeHint {
    QString signature;
    QString description;
    QString example;
    bool live = false;
    int active_start = -1, active_end = -1;
    int overload = 0, total = 0;
    QImage key_image{};
};
using EditorBreakpoints = QMap<int, SourceCondition>;
struct CodeLanguage {
    QString id, path;
    bool graph_modules = true;
    std::function<void(const QString&, int)> open_definition;
    ProgramFont glyphs;
    // The theme preview renders an unsaved palette without changing live editors.
    std::function<QColor(Ink)> preview_color;
    std::function<InkStyle(Ink)> preview_style;
    QString comment;
    std::function<bool(const QString&)> opens_block;
    std::function<QStringList(const QTextCursor&)> completions;
    std::function<CodeHint(const QTextCursor&)> hover;
    std::function<int(const QTextCursor&)> definition;
    std::function<QVector<int>(const QStringList&)> folds;
    std::function<void(int)> breakpoint;
    std::function<void(int, SourceCondition)> edit_breakpoint;
    std::function<CodeHint(const QString&)> documentation;
    std::function<bool(QChar)> token;
    Qt::CaseSensitivity sensitivity = Qt::CaseInsensitive;
};

class CodeEditor : public QPlainTextEdit {
  public:
    explicit CodeEditor(QWidget* parent = nullptr);
    void configure(CodeLanguage language);
    void refresh_colors();
    void set_type_hints(bool enabled);
    void install_wrap_action(QToolBar* toolbar);
    void set_word_wrap(bool enabled);
    struct TypeHint {
        int column;
        QString label;
        bool operator==(const TypeHint&) const = default;
    };
    QList<TypeHint> hints(int row) const {
        return type_hints_.value(row);
    }
    QFont hint_font() const;
    int hint_width(const QString& label) const;

    QString language_id() const {
        return language_.id;
    }
    void set_preview_text(const QString& text);
    QColor color(Ink role) const {
        return language_.preview_color ? language_.preview_color(role) : ink(role, language_.id);
    }
    InkStyle text_style(Ink role) const {
        return language_.preview_style ? language_.preview_style(role)
                                       : ink_style(role, language_.id);
    }
    struct Semantic {
        int start, length;
        Ink role;
        bool operator==(const Semantic&) const = default;
    };
    QList<Semantic> semantic(int block) const {
        return semantic_.value(block);
    }
    void set_annotations(QHash<int, QList<Semantic>> marks,
                         QHash<int, QList<TypeHint>> annotations);
    void set_source_path(const QString& path);
    const ProgramFont& glyphs() const {
        return language_.glyphs;
    }
    bool token_editor() const {
        return language_.id == "casio-basic";
    }
    void snap_selection();
    void set_search_matches(const QList<QPair<int, int>>& matches) {
        search_matches_ = matches;
        mark_line();
    }
    void mouseReleaseEvent(QMouseEvent* event) override;
    void insertFromMimeData(const QMimeData* source) override;
    void jump(int line);
    void set_diagnostic(int line, const QString& message);
    QList<int> breakpoint_lines() const;
    EditorBreakpoints breakpoint_conditions() const;
    void set_breakpoints(const EditorBreakpoints& points, int active = 0);
    void edit_breakpoint(int line);
    void fold_all(bool collapse);
    void toggle_fold(int header);
    void toggle_comment();
    struct WorkingCopy {
        std::unique_ptr<QTemporaryDir> folder;
        QString path, saved;
    };
    WorkingCopy suspend_external();
    void resume_external(WorkingCopy copy);
    CodeEditor* insertion_target();
    void open_external(const QString& suffix, const QString& name = {});
    QString external_path() const {
        return external_path_;
    }
    void watch_external(const QString& path, const QString& initial);
    bool read_external();
    bool sync_external(bool allow_discard = false);
    void detach_external();
    void refresh_folds();
    CodeHint hint_at(const QTextCursor& cursor) const;
    void go_to_definition();
    QString manual_symbol() const;

  protected:
    void contextMenuEvent(QContextMenuEvent* event) override;
    bool event(QEvent* event) override;
    bool viewportEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* target, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    QWidget gutter_;
    QCompleter& completer() {
        return completion_;
    }

  private:
    CodeLanguage language_;
    mutable LanguageClient lsp_;
    mutable QHash<QString, QImage> key_images_;
    QJsonArray issues_;
    QHash<int, QList<Semantic>> semantic_;
    bool show_types_ = false;
    bool condition_editor_ = false;
    QAction* wrap_ = nullptr;
    QHash<int, QList<TypeHint>> type_hints_;
    QList<QPair<int, int>> search_matches_;
    bool highlighting_ = false;
    int link_start_ = -1, link_end_ = -1;
    void analyze_tokens();
    void follow(const QTextCursor& cursor);
    QJsonObject target(const QTextCursor& cursor) const;
    int definition_at(const QTextCursor& cursor) const;
    bool edit_token(QKeyEvent* event);
    void paint_tokens(QPainter& painter, const QTextBlock& block, const QPointF& origin);
    void update_pointer(const QPoint& pos, bool ctrl);
    void keyReleaseEvent(QKeyEvent* event) override;
    QHash<QString, CodeHint> completion_hints_;
    QHash<QString, QJsonObject> completion_items_;
    QStringListModel options_;
    QCompleter completion_;
    QString completion_prefix_;
    QVector<int> ends_, parents_;
    QList<std::pair<QTextCursor, SourceCondition>> breakpoints_;
    int active_line_ = 0, error_line_ = 0;
    QString diagnostic_;
    bool stale_ = true;
    QTextBrowser *popup_ = nullptr, *signature_ = nullptr;
    QTimer analysis_, hover_, external_, parameters_;
    int zoom_points_ = 12, wheel_remainder_ = 0, overload_ = -1;
    void zoom_to(int points);
    void signature_help(int step = 0);
    void close_signature();
    void display(QTextBrowser* view, const CodeHint& hint, const QPoint& anchor,
                 bool has_definition, bool beside = false);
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
    void next_diagnostic(bool reverse);
    void indent_selection(bool outdent);
    QLabel* external_warning_ = nullptr;
    int failed_reads_ = 0;
};
} // namespace emu98::desktop
