#include "resource_profiles.hpp"
#include "code_editor.hpp"
#include "keybindings.hpp"
#include "localization.hpp"
#include "resource_library.hpp"
#include "workbench.hpp"
#include <QApplication>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QSet>
#include <QVBoxLayout>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <array>
#include <utility>

namespace emu98::desktop {
namespace {
struct Profile {
    QString ref, name, layout;
    EditorColors colors{};
    HostBindings bindings;
    bool builtin() const {
        return ref.startsWith("data:built-in/");
    }
    QString title() const {
        if (!builtin())
            return name;
        if (name == "Light")
            return ui("Light");
        if (name == "Dark")
            return ui("Dark");
        if (name == "Paper")
            return ui("Paper");
        return ui("Default");
    }
};

void check(bool ok) {
    if (!ok)
        throw Fault(ui("Invalid color scheme or keyboard shortcuts.").toStdString());
}
bool valid_title(const QString& text) {
    return !text.trimmed().isEmpty() && text.size() <= 96 &&
           std::ranges::all_of(text, [](QChar c) { return c.isPrint(); });
}

namespace textmate {
// A .tmTheme property list has a global settings dictionary followed by
// named scope selectors. Emu98-specific markers are ordinary scopes, so
// other TextMate consumers can read the rest of the file unchanged.
constexpr std::array globals{
    std::pair{Ink::background, "background"}, std::pair{Ink::text, "foreground"},
    std::pair{Ink::selection, "selection"}, std::pair{Ink::current, "lineHighlight"},
    std::pair{Ink::gutter, "gutter"}};
constexpr std::array scopes{std::pair{Ink::keyword, "keyword"},
                            std::pair{Ink::number, "constant.numeric"},
                            std::pair{Ink::string, "string"},
                            std::pair{Ink::comment, "comment"},
                            std::pair{Ink::op, "keyword.operator"},
                            std::pair{Ink::execution, "markup.changed.emu98.execution"},
                            std::pair{Ink::error, "invalid.illegal"},
                            std::pair{Ink::breakpoint, "markup.deleted.emu98.breakpoint"},
                            std::pair{Ink::variable, "variable"},
                            std::pair{Ink::function, "entity.name.function"},
                            std::pair{Ink::parameter, "variable.parameter"},
                            std::pair{Ink::property, "variable.other.property"},
                            std::pair{Ink::type, "entity.name.type"},
                            std::pair{Ink::builtin, "support.function"},
                            std::pair{Ink::constant, "constant.language"},
                            std::pair{Ink::module, "entity.name.namespace"}};
static_assert(globals.size() + scopes.size() == int(Ink::count));

QVariant read_value(QXmlStreamReader& in, int depth) {
    check(depth < 10);
    if (in.name() == QLatin1String("dict")) {
        QVariantMap dict;
        while (in.readNextStartElement()) {
            check(in.name() == QLatin1String("key"));
            const auto key = in.readElementText();
            check(!dict.contains(key) && in.readNextStartElement());
            dict.insert(key, read_value(in, depth + 1));
        }
        return dict;
    }
    if (in.name() == QLatin1String("array")) {
        QVariantList list;
        while (in.readNextStartElement())
            list.append(read_value(in, depth + 1));
        return list;
    }
    check(in.name() == QLatin1String("string") || in.name() == QLatin1String("integer") ||
          in.name() == QLatin1String("true") || in.name() == QLatin1String("false"));
    return in.readElementText();
}

QColor parse_color(const QString& code) {
    check(code.startsWith('#') && (code.size() == 7 || code.size() == 9));
    // In a TextMate theme the alpha byte goes last.
    const QColor result(code.size() == 9 ? "#" + code.right(2) + code.mid(1, 6) : code);
    check(result.isValid());
    return result;
}
void parse(Profile& profile, const QByteArray& bytes) {
    check(!bytes.contains("<!ENTITY") && !bytes.contains('\0'));
    QXmlStreamReader in(bytes);
    in.setEntityExpansionLimit(64);
    check(in.readNextStartElement() && in.name() == QLatin1String("plist") &&
          in.readNextStartElement() && in.name() == QLatin1String("dict"));
    const auto root = read_value(in, 0).toMap();
    check(!in.readNextStartElement());
    while (!in.atEnd())
        in.readNext();
    check(!in.hasError());
    profile.name = root.value("name").toString();
    const auto entries = root.value("settings").toList();
    check(!entries.empty());
    auto& palette = profile.colors;
    std::array<qsizetype, int(Ink::count)> ranks{};
    for (const auto& entry : entries) {
        const auto rule = entry.toMap();
        const auto settings = rule.value("settings").toMap();
        const auto selectors = rule.value("scope").toString().trimmed();
        if (selectors.isEmpty()) {
            for (const auto& [role, key] : globals)
                if (settings.contains(key))
                    palette[int(role)] = parse_color(settings.value(key).toString());
            continue;
        }
        if (!settings.contains("foreground"))
            continue;
        const auto fg = parse_color(settings.value("foreground").toString());
        for (const auto& selector : selectors.split(',')) {
            const auto name = selector.trimmed();
            if (name.isEmpty())
                continue;
            for (const auto& [role, scope] : scopes) {
                const auto target = QLatin1String(scope);
                if ((target == name || (target.startsWith(name) && target.size() > name.size() &&
                                        target.at(name.size()) == QLatin1Char('.'))) &&
                    ranks[int(role)] <= name.size()) {
                    ranks[int(role)] = name.size();
                    palette[int(role)] = fg;
                }
            }
        }
    }
    const auto fg = palette[int(Ink::text)];
    const auto bg = palette[int(Ink::background)];
    check(fg.isValid() && bg.isValid() && fg != bg);
    // Native themes often omit gutter and debugger-only roles.
    const bool dark = bg.lightness() < 128;
    const auto fallback = [&](Ink role, const QColor& color) {
        if (!palette[int(role)].isValid())
            palette[int(role)] = color;
    };
    fallback(Ink::selection, QApplication::palette().highlight().color());
    auto line = palette[int(Ink::selection)];
    line.setAlpha(28);
    fallback(Ink::current, line);
    fallback(Ink::gutter, dark ? bg.lighter(120) : bg.darker(104));
    fallback(Ink::execution, QColor(0xf6b21d));
    fallback(Ink::error, QColor(dark ? 0xff9393 : 0xba2828));
    fallback(Ink::breakpoint, QColor(0xc83232));
    for (auto& color : palette)
        if (!color.isValid())
            color = fg;
}

QByteArray serialize(const Profile& p) {
    QByteArray bytes;
    QXmlStreamWriter out(&bytes);
    out.setAutoFormatting(true);
    out.writeStartDocument();
    out.writeStartElement("plist");
    out.writeAttribute("version", "1.0");
    const auto item = [&](const QString& key, const QString& value) {
        out.writeTextElement("key", key);
        out.writeTextElement("string", value);
    };
    const auto color = [&](Ink role) {
        const auto value = p.colors[int(role)];
        auto text = value.name();
        if (value.alpha() != 255)
            text += value.name(QColor::HexArgb).mid(1, 2);
        return text.toUpper();
    };
    out.writeStartElement("dict");
    item("name", p.name);
    out.writeTextElement("key", "settings");
    out.writeStartElement("array");
    out.writeStartElement("dict");
    out.writeTextElement("key", "settings");
    out.writeStartElement("dict");
    for (const auto& [role, field] : globals)
        item(field, color(role));
    out.writeEndElement();
    out.writeEndElement();
    for (const auto& [role, scope] : scopes) {
        out.writeStartElement("dict");
        item("scope", scope);
        out.writeTextElement("key", "settings");
        out.writeStartElement("dict");
        item("foreground", color(role));
        out.writeEndElement();
        out.writeEndElement();
    }
    out.writeEndElement();
    out.writeEndElement();
    out.writeEndElement();
    out.writeEndDocument();
    return bytes;
}
} // namespace textmate

Profile parse_profile(const QString& path, bool editor) {
    const auto bytes = read_resource(path, 512 * 1024);
    Profile result;
    result.ref = path;
    if (editor) {
        textmate::parse(result, bytes);
    } else {
        const auto data = QJsonDocument::fromJson(bytes).object();
        result.name = data.value("name").toString();
        result.layout = data.value("keyboard-layout").toString();
        const auto bindings = data.value("bindings").toObject();
        check(data.value("format") == "e98hotkey" && data.value("version") == 1 &&
              (result.layout == "fx-9860" || result.layout == "fx-9860-slim" ||
               result.layout == "fx-fd10" || result.layout == "fx-cg100"));
        for (auto it = bindings.begin(); it != bindings.end(); ++it) {
            check(it.value().isArray());
            auto& values = result.bindings[it.key().toStdString()];
            for (const auto& entry : it.value().toArray()) {
                check(entry.isString() && !entry.toString().isEmpty() &&
                      entry.toString().size() <= 64);
                values.append(entry.toString());
            }
        }
        check((result.layout == "fx-fd10") == result.bindings.contains("SIDE_EXE") &&
              (result.layout == "fx-cg100") == result.bindings.contains("HOME") &&
              valid_host_bindings(result.bindings));
    }
    check(valid_title(result.name));
    return result;
}
void write_profile(const Profile& profile) {
    check(valid_title(profile.name) && !profile.builtin());
    if (profile.layout.isEmpty()) {
        check(profile.colors[int(Ink::background)] != profile.colors[int(Ink::text)]);
        write_resource(profile.ref, textmate::serialize(profile));
    } else {
        check(valid_host_bindings(profile.bindings));
        QJsonObject bindings;
        for (const auto& [key, values] : profile.bindings)
            bindings.insert(QString::fromStdString(key), QJsonArray::fromStringList(values));
        write_resource(profile.ref, QJsonDocument(QJsonObject{{"format", "e98hotkey"},
                                                              {"version", 1},
                                                              {"name", profile.name},
                                                              {"keyboard-layout", profile.layout},
                                                              {"bindings", bindings}})
                                        .toJson());
    }
}
QString category(bool editor) {
    return editor ? QStringLiteral("editor") : QStringLiteral("hotkey");
}

std::vector<Profile> library(const QString& layout) {
    const bool editor = layout.isEmpty();
    std::vector<Profile> profiles;
    for (bool built : {true, false})
        for (const auto& ref : resource_files(category(editor), built)) {
            try {
                auto item = parse_profile(ref, editor);
                if (item.layout == layout)
                    profiles.push_back(std::move(item));
            } catch (const std::exception&) {
                // A malformed file in a user folder must not block startup.
            }
        }
    return profiles;
}
const Profile* find_profile(const std::vector<Profile>& profiles, const QString& ref) {
    const auto found = std::ranges::find(profiles, ref, &Profile::ref);
    return found != profiles.end() ? &*found : nullptr;
}

constexpr std::array languages{"casio-basic", "e98macro", "casio-python"};
struct Themes {
    EditorSelections refs;
    std::array<EditorColors, languages.size()> palettes;
};
QString theme_key(std::size_t i) {
    return QStringLiteral("editor/theme/") + languages.at(i);
}
Themes resolve(const EditorSelections& selection) {
    const auto profiles = library({});
    Themes result;
    for (std::size_t i = 0; i < languages.size(); ++i) {
        auto* selected = find_profile(profiles, selection[i]);
        if (!selected && QApplication::palette().base().color().lightness() < 128)
            selected = find_profile(profiles, "data:built-in/editor/02-dark.e98editor");
        if (!selected && !profiles.empty())
            selected = &profiles.front();
        if (selected) {
            result.refs[i] = selected->ref;
            result.palettes[i] = selected->colors;
        } else {
            // Keep the editor usable when started outside its distribution.
            auto& palette = result.palettes[i];
            palette.fill(QApplication::palette().text().color());
            palette[int(Ink::background)] = QApplication::palette().base().color();
            palette[int(Ink::gutter)] = QApplication::palette().alternateBase().color();
            palette[int(Ink::selection)] = QApplication::palette().highlight().color();
        }
    }
    return result;
}
Themes& active() {
    static Themes themes = [] {
        EditorSelections prefs;
        const QSettings settings;
        for (std::size_t i = 0; i < languages.size(); ++i)
            prefs[i] = settings.value(theme_key(i)).toString();
        return resolve(prefs);
    }();
    return themes;
}
QIcon swatch(const EditorColors& colors) {
    QPixmap sample(42, 18);
    sample.fill(colors[int(Ink::background)]);
    QPainter painter(&sample);
    int x = 3;
    for (const auto role :
         {Ink::keyword, Ink::function, Ink::parameter, Ink::string, Ink::comment}) {
        painter.fillRect(x, 4, 5, 10, colors[int(role)]);
        x += 8;
    }
    painter.end();
    return QIcon(sample);
}

QWidget* theme_editor(QWidget* parent, Profile& profile) {
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* syntax = new QComboBox(page);
    syntax->addItems({"CASIO Python", "CASIO BASIC", "E98MACRO BASIC"});
    syntax->setToolTip(ui("Preview"));
    layout->addWidget(syntax);
    auto* preview = new QLabel(page);
    preview->setObjectName("editor-theme-preview");
    preview->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    preview->setTextFormat(Qt::RichText);
    preview->setAutoFillBackground(true);
    preview->setFrameShape(QFrame::StyledPanel);
    preview->setMargin(6);
    layout->addWidget(preview);
    auto* table = new QTableWidget(int(Ink::count), 2, page);
    table->setObjectName("editor-colors");
    table->setHorizontalHeaderLabels({ui("Name"), ui("Color")});
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->verticalHeader()->setDefaultSectionSize(28);
    layout->addWidget(table, 1);
    auto& colors = profile.colors;
    const auto refresh = [&colors, table, preview, syntax] {
        auto palette = preview->palette();
        palette.setColor(QPalette::Window, colors[int(Ink::background)]);
        palette.setColor(QPalette::WindowText, colors[int(Ink::text)]);
        preview->setPalette(palette);
        const auto fragment = [&colors](Ink role, const QString& src) {
            return QStringLiteral("<span style='color:%1'>%2</span>")
                .arg(colors[int(role)].name(), src.toHtmlEscaped());
        };
        if (syntax->currentIndex() == 1) {
            preview->setText(fragment(Ink::keyword, "For ") + fragment(Ink::number, "1") +
                             fragment(Ink::op, "→") + fragment(Ink::variable, "I") +
                             fragment(Ink::keyword, " To ") + fragment(Ink::number, "10") + "<br>" +
                             fragment(Ink::builtin, "Locate ") + fragment(Ink::number, "1,1") +
                             "," + fragment(Ink::variable, "I") + "<br>" +
                             fragment(Ink::keyword, "Next"));
        } else if (syntax->currentIndex() == 2) {
            preview->setText(fragment(Ink::keyword, "IF ") + fragment(Ink::module, "Calc") +
                             fragment(Ink::property, ".IsOn ") + fragment(Ink::keyword, "THEN") +
                             "<br>&nbsp;&nbsp;&nbsp;&nbsp;" + fragment(Ink::keyword, "TAP ") +
                             fragment(Ink::constant, "SHIFT") + "<br>&nbsp;&nbsp;&nbsp;&nbsp;" +
                             fragment(Ink::keyword, "WAIT ") + fragment(Ink::number, "600ms") +
                             "<br>" + fragment(Ink::keyword, "END IF"));
        } else
            preview->setText(
                fragment(Ink::keyword, "def ") + fragment(Ink::function, "add") + "(" +
                fragment(Ink::parameter, "x") + ": " + fragment(Ink::type, "int") + ", " +
                fragment(Ink::parameter, "y") + ": " + fragment(Ink::type, "int") +
                "):<br>&nbsp;&nbsp;&nbsp;&nbsp;" + fragment(Ink::keyword, "return ") +
                fragment(Ink::parameter, "x") + fragment(Ink::op, " + ") +
                fragment(Ink::parameter, "y") + "<br>" + fragment(Ink::variable, "total") + " = " +
                fragment(Ink::function, "add") + "(" + fragment(Ink::number, "1") + ", " +
                fragment(Ink::number, "2") + ")&nbsp; " + fragment(Ink::comment, "# 3") + "<br>" +
                fragment(Ink::builtin, "print") + "(" + fragment(Ink::string, "\"sum\"") + ", " +
                fragment(Ink::variable, "total") + ")");
        for (int row = 0; row < table->rowCount(); ++row) {
            auto* button = qobject_cast<QPushButton*>(table->cellWidget(row, 1));
            const auto color = colors[row];
            QPixmap tile(20, 16);
            tile.fill(color);
            if (button) {
                button->setText(color.name().toUpper());
                button->setIcon(QIcon(tile));
                button->setIconSize(tile.size());
            } else {
                auto* item = table->item(row, 1);
                item->setText(color.name().toUpper());
                item->setIcon(QIcon(tile));
            }
        }
    };
    const QStringList labels = {ui("Background"),
                                ui("Text"),
                                ui("Keywords"),
                                ui("Numbers"),
                                ui("Strings"),
                                ui("Comments"),
                                ui("Operators"),
                                ui("Selection"),
                                ui("Current line"),
                                ui("Execution line"),
                                ui("Error"),
                                ui("Breakpoint"),
                                ui("Line number area"),
                                ui("Variables"),
                                ui("Functions"),
                                ui("Parameters"),
                                ui("Properties"),
                                ui("Types"),
                                ui("Built-in functions"),
                                ui("Constants"),
                                ui("Modules")};
    for (int row = 0; row < table->rowCount(); ++row) {
        auto* item = new QTableWidgetItem(labels.at(row));
        for (const auto& [id, scope] : textmate::scopes)
            if (int(id) == row)
                item->setToolTip(scope);
        table->setItem(row, 0, item);
        if (profile.builtin()) {
            auto* color = new QTableWidgetItem;
            color->setToolTip(ui("Create a copy to edit this preset."));
            table->setItem(row, 1, color);
        } else {
            auto* button = new QPushButton(table);
            button->setAccessibleName(labels.at(row));
            table->setCellWidget(row, 1, button);
            button->setToolTip(ui("Choose a color for %1").arg(labels.at(row)));
            QObject::connect(button, &QPushButton::clicked, page, [row, table, &colors, refresh] {
                const auto color =
                    QColorDialog::getColor(colors[row], table, table->item(row, 0)->text());
                if (color.isValid()) {
                    colors[row] = color;
                    refresh();
                }
            });
        }
    }
    QObject::connect(syntax, &QComboBox::currentIndexChanged, page, refresh);
    refresh();
    return page;
}

// A single two-pane library for native themes and keyboard layouts. All
// changes are staged locally and validated before touching the user files.
class ProfileManager final : public QDialog {
    const QString layout_id_;
    const bool editor_;
    const QString category_;
    std::vector<Profile> profiles_;
    std::vector<QString> removed_;
    QSet<QString> modified_;
    QListWidget* list_;
    QPushButton *rename_, *remove_, *create_, *accept_;
    QVBoxLayout* detail_;
    QWidget* page_ = nullptr;
    int index_ = -1;

    Profile& selected() {
        return profiles_.at(std::size_t(index_));
    }
    void warn(const std::exception& error) {
        QMessageBox::warning(this, windowTitle(), localized_error(error.what()));
    }
    bool sync() {
        if (!page_ || index_ < 0 || selected().builtin())
            return true;
        try {
            auto& item = selected();
            if (editor_) {
                if (item.colors[int(Ink::text)] == item.colors[int(Ink::background)])
                    throw Fault(ui("Text and background colors must differ.").toStdString());
            } else {
                auto bindings = read_host_bindings_editor(page_);
                if (bindings != item.bindings) {
                    item.bindings = std::move(bindings);
                    modified_.insert(item.ref);
                }
            }
            return true;
        } catch (const std::exception& e) {
            warn(e);
            return false;
        }
    }
    void clear_detail() {
        delete page_;
        page_ = nullptr;
        index_ = -1;
    }
    void switch_to(int index) {
        clear_detail();
        index_ = index;
        const bool valid = index_ >= 0;
        const bool editable = valid && !selected().builtin();
        rename_->setEnabled(editable);
        remove_->setEnabled(editable);
        accept_->setEnabled(valid);
        create_->setEnabled(valid);
        if (!valid)
            return;
        if (editor_) {
            page_ = theme_editor(this, selected());
            if (editable) {
                for (auto* b : page_->findChildren<QPushButton*>())
                    connect(b, &QPushButton::clicked, this,
                            [this] { modified_.insert(selected().ref); });
            }
        } else {
            page_ = host_bindings_editor(this, selected().bindings, !editable);
            page_->setToolTip(editable ? ui("Click a shortcut cell, then press the desired keys.")
                                       : ui("Create a copy to edit this preset."));
        }
        detail_->addWidget(page_, 1);
    }
    void rebuild(int index) {
        const QSignalBlocker block(list_);
        list_->clear();
        for (const bool builtin : {true, false}) {
            auto* header = new QListWidgetItem(builtin ? ui("Built-in") : ui("User"), list_);
            header->setFlags(Qt::NoItemFlags);
            auto font = header->font();
            font.setBold(true);
            header->setFont(font);
            for (int i = 0; i < int(profiles_.size()); ++i) {
                const auto& p = profiles_[std::size_t(i)];
                if (p.builtin() != builtin)
                    continue;
                auto* item = new QListWidgetItem(p.title(), list_);
                if (editor_)
                    item->setIcon(swatch(p.colors));
                item->setData(Qt::UserRole, i);
                item->setToolTip(QFileInfo(p.ref).fileName());
                if (i == index)
                    list_->setCurrentItem(item);
            }
        }
        switch_to(index);
    }
    QString unique_name(const QString& name) const {
        QString candidate = name.left(96);
        int index = 2;
        while (std::ranges::any_of(profiles_, [&](const Profile& p) {
            return p.title().compare(candidate, Qt::CaseInsensitive) == 0;
        }))
            candidate = name.left(88) + " (" + QString::number(index++) + ")";
        return candidate;
    }
    void append(Profile item) {
        item.name = unique_name(item.name);
        auto ref = new_resource_path(category_, item.name);
        int i = 2;
        // Two pending names can normalize to the same portable filename.
        // Keep the counter ahead of any normalization or truncation.
        while (find_profile(profiles_, ref))
            ref = new_resource_path(category_, QString::number(i++) + "-" + item.name);
        item.ref = ref;
        modified_.insert(ref);
        clear_detail();
        profiles_.push_back(std::move(item));
        rebuild(int(profiles_.size()) - 1);
    }
    void name_dialog(bool copy) {
        if (!sync())
            return;
        const auto title = copy ? ui("New…") : ui("Rename…");
        const auto initial = copy ? unique_name(selected().title()) : selected().name;
        const auto name =
            QInputDialog::getText(this, title, ui("Name"), QLineEdit::Normal, initial).trimmed();
        if (name.isEmpty() || (!copy && name == selected().name))
            return;
        if (!valid_title(name) || unique_name(name) != name) {
            QMessageBox::warning(this, title, ui("Choose a unique name."));
            return;
        }
        try {
            if (copy) {
                auto item = selected();
                item.name = name;
                append(std::move(item));
            } else {
                selected().name = name;
                modified_.insert(selected().ref);
                rebuild(index_);
            }
        } catch (const std::exception& e) {
            warn(e);
        }
    }
    void import_items() {
        if (!sync())
            return;
        const auto files =
            QFileDialog::getOpenFileNames(this, ui("Import…"), file_dialog_directory(),
                                          editor_ ? ui("Editor colors (*.e98editor *.tmTheme)")
                                                  : ui("Keyboard shortcuts (*.e98hotkey)"));
        for (const auto& path : files) {
            try {
                auto item = parse_profile(path, editor_);
                if (item.layout != layout_id_)
                    throw Fault(
                        ui("This shortcut set uses a different keyboard layout.").toStdString());
                append(std::move(item));
            } catch (const std::exception& e) {
                warn(e);
            }
        }
    }
    void save() {
        if (!sync())
            return;
        try {
            for (const auto& profile : profiles_)
                if (modified_.contains(profile.ref))
                    write_profile(profile);
            for (const auto& path : removed_)
                trash_resource(path);
            accept();
        } catch (const std::exception& e) {
            warn(e);
        }
    }

  public:
    ProfileManager(QWidget* parent, const QString& layout, const QString& ref)
        : QDialog(parent), layout_id_(layout), editor_(layout.isEmpty()),
          category_(category(editor_)), profiles_(library(layout)) {
        setObjectName(category_ + "-manager");
        setWindowTitle((editor_ ? ui("Editor colors") : ui("Keyboard shortcuts")) + " - Emu98");
        resize(845, 585);
        auto* outer = new QVBoxLayout(this);
        auto* panes = new QHBoxLayout;
        outer->addLayout(panes, 1);
        auto* left = new QVBoxLayout;
        panes->addLayout(left, 2);
        if (!editor_) {
            const auto title = layout == "fx-cg100"       ? QStringLiteral("fx-CG100")
                               : layout == "fx-fd10"      ? QStringLiteral("fx-FD10 Pro")
                               : layout == "fx-9860-slim" ? QStringLiteral("fx-9860G Slim")
                                                          : QStringLiteral("fx-9860");
            left->addWidget(new QLabel(ui("Keyboard layout: %1").arg(title), this));
        }
        list_ = new QListWidget(this);
        list_->setObjectName(objectName() + "-list");
        list_->setIconSize(QSize(42, 18));
        list_->setMinimumWidth(210);
        left->addWidget(list_, 1);
        auto* actions = new QHBoxLayout;
        left->addLayout(actions);
        create_ = new QPushButton(ui("New…"), this);
        create_->setObjectName(objectName() + "-new");
        rename_ = new QPushButton(ui("Rename…"), this);
        remove_ = new QPushButton(ui("Delete"), this);
        actions->addWidget(create_);
        actions->addWidget(rename_);
        actions->addWidget(remove_);
        auto* transfer = new QHBoxLayout;
        left->addLayout(transfer);
        auto* load = new QPushButton(ui("Import…"), this);
        auto* directory = new QPushButton(ui("Open directory"), this);
        transfer->addWidget(load);
        transfer->addWidget(directory);
        detail_ = new QVBoxLayout;
        panes->addLayout(detail_, 3);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttons->button(QDialogButtonBox::Cancel)->setText(ui("Cancel"));
        accept_ = buttons->button(QDialogButtonBox::Ok);
        accept_->setText(editor_ ? ui("Save") : ui("Apply"));
        outer->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] { save(); });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(list_, &QListWidget::currentItemChanged, this,
                [this](QListWidgetItem* item, QListWidgetItem* old) {
                    if (!item || !item->data(Qt::UserRole).isValid())
                        return;
                    if (!sync()) {
                        const QSignalBlocker block(list_);
                        list_->setCurrentItem(old);
                        return;
                    }
                    switch_to(item->data(Qt::UserRole).toInt());
                });
        connect(create_, &QPushButton::clicked, this, [this] { name_dialog(true); });
        connect(rename_, &QPushButton::clicked, this, [this] { name_dialog(false); });
        connect(remove_, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, ui("Delete"), ui("Delete %1?").arg(selected().title()),
                                      QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) != QMessageBox::Yes)
                return;
            const auto target = selected().ref;
            if (QFileInfo::exists(resource_path(target)))
                removed_.push_back(target);
            modified_.remove(target);
            const auto pos = index_;
            clear_detail();
            profiles_.erase(profiles_.begin() + pos);
            rebuild(std::min(pos, int(profiles_.size()) - 1));
        });
        connect(load, &QPushButton::clicked, this, [this] { import_items(); });
        connect(directory, &QPushButton::clicked, this, [this] {
            try {
                open_resource_directory(category_);
            } catch (const std::exception& e) {
                warn(e);
            }
        });
        const auto item = std::ranges::find(profiles_, ref, &Profile::ref);
        rebuild(item != profiles_.end() ? int(item - profiles_.begin())
                : profiles_.empty()     ? -1
                                        : 0);
    }
    QString current() const {
        return index_ < 0 ? QString{} : profiles_[std::size_t(index_)].ref;
    }
};
} // namespace
QString import_profile(const QString& path, bool editor) {
    (void)parse_profile(path, editor);
    return import_resource_file(path, category(editor));
}
QString hotkey_layout(const QString& reference) {
    return parse_profile(reference, false).layout;
}

QColor ink(Ink role, const QString& language) {
    const auto i = language == "casio-python" ? 2 : language == "e98macro" ? 1 : 0;
    return active().palettes[i][int(role)];
}
EditorSelections editor_selections() {
    return active().refs;
}
void save_colors(const EditorSelections& draft) {
    const auto updated = resolve(draft);
    QSettings settings;
    for (std::size_t i = 0; i < languages.size(); ++i)
        settings.setValue(theme_key(i), updated.refs[i]);
    if (active().refs == updated.refs && active().palettes == updated.palettes)
        return;
    active() = updated;
    for (auto* w : QApplication::allWidgets())
        if (auto* editor = dynamic_cast<CodeEditor*>(w))
            editor->refresh_colors();
}

void edit_colors(QFormLayout* form, EditorSelections& draft) {
    auto* page = form->parentWidget();
    std::array<QComboBox*, languages.size()> boxes{};
    constexpr std::array titles{"CASIO BASIC", "E98MACRO BASIC", "CASIO Python"};
    auto* manager = new QPushButton(ui("Manage editor color schemes…"), page);
    manager->setObjectName("manage-editor");
    for (std::size_t i = 0; i < languages.size(); ++i) {
        auto* box = boxes[i] = new QComboBox(page);
        box->setObjectName(QStringLiteral("editor-theme-") + languages[i]);
        box->setIconSize(QSize(42, 18));
        form->addRow(QString::fromLatin1(titles[i]), box);
        const auto tip = ui("Use this color scheme for %1.").arg(titles[i]);
        box->setToolTip(tip);
        form->labelForField(box)->setToolTip(tip);
        QObject::connect(box, &QComboBox::currentIndexChanged, page, [i, box, &draft, manager] {
            draft[i] = box->currentData().toString();
            manager->setProperty("theme", draft[i]);
        });
    }
    form->addRow(manager);
    const auto reload = [boxes, &draft] {
        const auto themes = library({});
        for (std::size_t i = 0; i < languages.size(); ++i) {
            auto* box = boxes[i];
            const QSignalBlocker block(box);
            box->clear();
            for (const auto& p : themes)
                box->addItem(swatch(p.colors), p.title(), p.ref);
            box->setCurrentIndex(std::max(0, box->findData(draft[i])));
            draft[i] = box->currentData().toString();
        }
    };
    reload();
    manager->setProperty("theme", draft.front());
    QObject::connect(manager, &QPushButton::clicked, page, [page, manager, reload] {
        ProfileManager dialog(page, {}, manager->property("theme").toString());
        if (dialog.exec() == QDialog::Accepted) {
            manager->setProperty("theme", dialog.current());
            reload();
        }
    });
}

void CalculatorWindow::select_hotkeys(const QString& reference, bool remember) {
    const auto key = QStringLiteral("input/layout/") + keyboard_layout_;
    const auto ref = reference.isEmpty() ? QSettings().value(key).toString() : reference;
    const auto profiles = library(keyboard_layout_);
    const auto* selected = find_profile(profiles, ref);
    if (!selected && !reference.isEmpty())
        throw Fault(ui("This shortcut set uses a different keyboard layout.").toStdString());
    if (!selected && !profiles.empty())
        selected = &profiles.front();
    bindings_ = selected ? selected->bindings
                         : default_host_bindings(keyboard_layout_ == "fx-fd10",
                                                 keyboard_layout_ == "fx-cg100");
    hotkey_profile_ = selected ? selected->ref : QString{};
    if (remember && !test_mode_)
        QSettings().setValue(key, hotkey_profile_);
}
void CalculatorWindow::rebuild_hotkey_menu(QMenu* menu) {
    menu->clear();
    for (const auto& p : library(keyboard_layout_)) {
        auto* pick = menu->addAction(p.title().replace("&", "&&"));
        pick->setCheckable(true);
        pick->setData(p.ref);
        pick->setChecked(p.ref == hotkey_profile_);
        connect(pick, &QAction::triggered, this, [this, ref = p.ref] {
            release_inputs();
            try {
                select_hotkeys(ref, true);
            } catch (const std::exception& e) {
                QMessageBox::warning(this, ui("Keyboard shortcuts"), localized_error(e.what()));
            }
        });
    }
    menu->addSeparator();
    auto* manage = menu->addAction(ui("Manage keyboard shortcuts…"));
    manage->setObjectName("manage-hotkeys");
    connect(manage, &QAction::triggered, this, [this] {
        release_inputs();
        ProfileManager dialog(this, keyboard_layout_, hotkey_profile_);
        if (dialog.exec() == QDialog::Accepted) {
            try {
                select_hotkeys(dialog.current(), true);
            } catch (const std::exception& e) {
                QMessageBox::warning(this, ui("Keyboard shortcuts"), localized_error(e.what()));
            }
        }
    });
}
} // namespace emu98::desktop
