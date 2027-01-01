#include "validated_input.hpp"
#include "desktop_shell.hpp"
#include "manual.hpp"
#include "resource_profiles.hpp"
#include "program_language.hpp"
#include "lua_editor.hpp"
#include "keybindings.hpp"
#include "localization.hpp"
#include "resource_library.hpp"
#include "workbench.hpp"
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QStringListModel>
#include <QFormLayout>
#include <QHash>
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
#include <QTreeWidget>
#include <QToolButton>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <algorithm>
#include <array>
#include <utility>

namespace emu98::desktop {
QString keyboard_layout_title(const QString& layout) {
    if (layout == "fx-fd10")
        return QStringLiteral("fx-FD10 Pro");
    if (layout == "fx-9860-slim")
        return QStringLiteral("fx-9860G Slim");
    return layout == "fx-9860" ? QStringLiteral("fx-9860G") : layout;
}

namespace {
constexpr std::array keyboard_layouts{"fx-9860", "fx-9860-slim", "fx-fd10"};
using FontStyles = std::array<InkStyle, int(Ink::count)>;
struct Profile {
    QString ref, name, layout;
    EditorColors colors{};
    FontStyles fonts{};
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
        return name == "Default" ? ui("Default") : name;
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
constexpr std::array globals{std::pair{Ink::background, "background"},
                             std::pair{Ink::text, "foreground"},
                             std::pair{Ink::selection, "selection"},
                             std::pair{Ink::current, "lineHighlight"},
                             std::pair{Ink::gutter, "gutter"},
                             std::pair{Ink::inlay_background, "editorInlayHint.typeBackground"}};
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
                            std::pair{Ink::module, "entity.name.namespace"},
                            std::pair{Ink::inlay_type, "editorInlayHint.typeForeground"}};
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
bool font_role(Ink role) {
    return (role >= Ink::keyword && role <= Ink::op) ||
           (role >= Ink::variable && role <= Ink::inlay_type);
}
InkStyle parse_font(const QString& value) {
    const auto words = value.simplified().toLower().split(' ');
    return {words.contains("bold"), words.contains("italic"), words.contains("underline"),
            words.contains("strikethrough")};
}
QString serialize_font(const InkStyle& font) {
    QStringList words;
    if (font.bold)
        words << "bold";
    if (font.italic)
        words << "italic";
    if (font.underline)
        words << "underline";
    if (font.strike)
        words << "strikethrough";
    return words.join(' ');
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
    // Each property cascades independently. An empty scoped fontName
    // explicitly resets a more general selector to the document font.
    std::array<qsizetype, int(Ink::count)> color_ranks{}, font_ranks{}, family_ranks{};
    for (const auto& entry : entries) {
        const auto rule = entry.toMap();
        const auto settings = rule.value("settings").toMap();
        const auto selectors = rule.value("scope").toString().trimmed();
        const bool has_family = settings.contains("fontName");
        const auto family = settings.value("fontName").toString().trimmed();
        check(family.isEmpty() || valid_title(family));
        if (selectors.isEmpty()) {
            if (has_family)
                profile.fonts[int(Ink::text)].family = family;
            for (const auto& [role, key] : globals)
                if (settings.contains(key))
                    palette[int(role)] = parse_color(settings.value(key).toString());
            continue;
        }
        const bool has_font = settings.contains("fontStyle");
        const auto font = parse_font(settings.value("fontStyle").toString());
        const auto fg = settings.contains("foreground")
                            ? parse_color(settings.value("foreground").toString())
                            : QColor{};
        for (const auto& selector : selectors.split(',')) {
            const auto name = selector.trimmed();
            if (name.isEmpty())
                continue;
            for (const auto& [role, scope] : scopes) {
                const auto target = QLatin1String(scope);
                if (target != name && !(target.startsWith(name) && target.size() > name.size() &&
                                        target.at(name.size()) == QLatin1Char('.')))
                    continue;
                const auto index = int(role);
                if (fg.isValid() && color_ranks[index] <= name.size()) {
                    color_ranks[index] = name.size();
                    palette[index] = fg;
                }
                if (font_role(role)) {
                    auto& style = profile.fonts[index];
                    if (has_font && font_ranks[index] <= name.size()) {
                        font_ranks[index] = name.size();
                        const auto saved_family = style.family;
                        style = font;
                        style.family = saved_family;
                    }
                    if (has_family && family_ranks[index] <= name.size()) {
                        family_ranks[index] = name.size();
                        style.family = family;
                    }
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
    fallback(Ink::inlay_type, palette[int(Ink::type)].isValid() ? palette[int(Ink::type)] : fg);
    const auto hint = palette[int(Ink::inlay_type)];
    const auto mix = [](int paper, int text) { return (paper * 7 + text) / 8; };
    fallback(Ink::inlay_background, QColor(mix(bg.red(), hint.red()), mix(bg.green(), hint.green()),
                                           mix(bg.blue(), hint.blue())));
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
    if (!p.fonts[int(Ink::text)].family.isEmpty())
        item("fontName", p.fonts[int(Ink::text)].family);
    out.writeEndElement();
    out.writeEndElement();
    for (const auto& [role, scope] : scopes) {
        out.writeStartElement("dict");
        item("scope", scope);
        out.writeTextElement("key", "settings");
        out.writeStartElement("dict");
        item("foreground", color(role));
        if (font_role(role)) {
            const auto& style = p.fonts[int(role)];
            item("fontStyle", serialize_font(style));
            item("fontName", style.family);
        }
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
              std::ranges::any_of(keyboard_layouts,
                                  [&](const auto* id) { return result.layout == id; }));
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
              (result.layout == "fx-9860-slim") == result.bindings.contains("HELP") &&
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

std::vector<Profile> library(const QString& layout, bool all_layouts = false) {
    const bool editor = layout.isEmpty() && !all_layouts;
    std::vector<Profile> profiles;
    for (bool built : {true, false})
        for (const auto& ref : resource_files(category(editor), built)) {
            try {
                auto item = parse_profile(ref, editor);
                if (all_layouts || item.layout == layout)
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

constexpr std::array languages{"casio-basic", "lua", "casio-python"};
struct Themes {
    EditorSelections refs;
    std::array<EditorColors, languages.size()> palettes;
    std::array<FontStyles, languages.size()> fonts{};
};
QString theme_key(std::size_t i) {
    return QStringLiteral("editor/theme/") + languages.at(i);
}
// Keep missing names in the document so editing a portable theme on a
// different computer never discards its author's font choices.
FontStyles local_fonts(FontStyles fonts) {
    for (auto& style : fonts)
        if (!style.family.isEmpty() && !QFontDatabase::hasFamily(style.family))
            style.family.clear();
    return fonts;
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
            result.fonts[i] = local_fonts(selected->fonts);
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

QWidget* theme_editor(QWidget* parent, Profile& profile, QString& language,
                      const ProgramFont& glyphs) {
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* syntax = new QComboBox(page);
    syntax->addItems({"MicroPython", "Casio BASIC", "Lua"});
    syntax->setObjectName("editor-theme-language");
    syntax->setCurrentIndex(language == "casio-basic" ? 1 : language == "lua" ? 2 : 0);
    syntax->setToolTip(ui("Preview"));
    layout->addWidget(syntax);
    // A preview is a real, read-only editor. Keep the language server offline
    // and resolve all colors and fonts against the unsaved profile.
    auto resolved_fonts = std::make_shared<FontStyles>(local_fonts(profile.fonts));
    const auto sample = [&](const QString& id, const char* name, const QString& source) {
        auto* code = new CodeEditor(page);
        code->setObjectName(QString::fromLatin1(name));
        code->setReadOnly(true);
        code->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        code->setFocusPolicy(Qt::StrongFocus);
        code->setTabChangesFocus(true);
        CodeLanguage syntax_sample;
        syntax_sample.id = id;
        if (syntax_sample.id == "casio-basic")
            syntax_sample.glyphs = glyphs;
        syntax_sample.preview_color = [&profile](Ink role) { return profile.colors[int(role)]; };
        syntax_sample.preview_style = [resolved_fonts](Ink role) {
            return resolved_fonts->at(int(role));
        };
        code->configure(std::move(syntax_sample));
        if (id == "lua")
            new lua::Highlighter(code);
        else
            (new programs::Highlight(code))->set_python(id == "casio-python");
        code->setPlainText(source);
        layout->addWidget(code);
        return code;
    };
    auto* python = sample("casio-python", "editor-theme-preview",
                          QStringLiteral("def add(x: int, y: int):\n    return x + y\ntotal = "
                                         "add(1, 2)  # 3\nprint(\"sum\", total)"));
    python->set_annotations({{0,
                              {{4, 3, Ink::function},
                               {8, 1, Ink::parameter},
                               {11, 3, Ink::type},
                               {16, 1, Ink::parameter},
                               {19, 3, Ink::type}}},
                             {1, {{11, 1, Ink::parameter}, {15, 1, Ink::parameter}}},
                             {2, {{0, 5, Ink::variable}, {8, 3, Ink::function}}},
                             {3, {{13, 5, Ink::variable}}}},
                            {{0, {{23, QStringLiteral("→ int")}}}});
    auto* basic = sample("casio-basic", "editor-theme-basic-preview",
                         QStringLiteral("For 1→I To 10\nLocate 1,1,I\nNext"));
    auto* script =
        sample("lua", "editor-theme-lua-preview",
               QStringLiteral("if calc.isOn then\n    tap \"SHIFT\"\n    wait \"600ms\"\nend"));
    const std::array samples{python, basic, script};
    auto* table = new QTableWidget(int(Ink::count), 4, page);
    table->setObjectName("editor-colors");
    table->setHorizontalHeaderLabels({ui("Name"), ui("Color"), ui("Font"), ui("Font style")});
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->horizontalHeader()->setMinimumSectionSize(84);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->verticalHeader()->setDefaultSectionSize(
        std::max(30, table->fontMetrics().height() + 12));
    layout->addWidget(table, 1);
    auto& colors = profile.colors;
    auto& fonts = profile.fonts;
    const auto refresh = [&colors, &fonts, table, samples, syntax, resolved_fonts] {
        *resolved_fonts = local_fonts(fonts);
        for (std::size_t i = 0; i < samples.size(); ++i) {
            auto* code = samples[i];
            const bool current = int(i) == syntax->currentIndex();
            code->setVisible(current);
            if (current) {
                code->refresh_colors();
                code->setFixedHeight(code->fontMetrics().lineSpacing() * 4 + 16);
            }
        }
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
                                ui("Modules"),
                                ui("Inlay hint text"),
                                ui("Inlay hint background")};
    auto families = QFontDatabase::families();
    families.removeIf([](const QString& name) { return QFontDatabase::isPrivateFamily(name); });
    // Avoid populating a separate full font list for every semantic role.
    const auto inherited = ui("Use text font");
    families.prepend(inherited);
    QStringListModel* choices = nullptr;
    constexpr std::array attributes{&InkStyle::bold, &InkStyle::italic, &InkStyle::underline,
                                    &InkStyle::strike};
    constexpr std::array letters{"B", "I", "U", "S"};
    const std::array tips{ui("Bold"), ui("Italic"), ui("Underline"), ui("Strikethrough")};
    for (int row = 0; row < table->rowCount(); ++row) {
        auto* item = new QTableWidgetItem(labels.at(row));
        for (const auto& [id, scope] : textmate::scopes)
            if (int(id) == row)
                item->setToolTip(scope);
        table->setItem(row, 0, item);
        if (textmate::font_role(Ink(row)) || Ink(row) == Ink::text) {
            const auto fallback = Ink(row) == Ink::text ? ui("Default") : inherited;
            const auto& current = fonts[row].family;
            if (profile.builtin()) {
                auto* name = new QTableWidgetItem(current.isEmpty() ? fallback : current);
                name->setToolTip(ui("Create a copy to edit this preset."));
                table->setItem(row, 2, name);
            } else {
                auto* box = new QComboBox(table);
                box->setObjectName(QStringLiteral("ink-family-%1").arg(row));
                box->setAccessibleName(labels.at(row) + " " + ui("Font"));
                box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
                box->setMinimumContentsLength(4);
                if (Ink(row) == Ink::text || (!current.isEmpty() && !families.contains(current))) {
                    auto options = families;
                    options.front() = fallback;
                    box->addItems(options);
                    if (!current.isEmpty() && !families.contains(current)) {
                        box->addItem(current);
                        box->setItemData(box->count() - 1, ui("Font unavailable on this computer."),
                                         Qt::ToolTipRole);
                    }
                } else {
                    if (!choices)
                        choices = new QStringListModel(families, page);
                    box->setModel(choices);
                }
                box->setCurrentIndex(current.isEmpty() ? 0 : box->findText(current));
                const auto family_changed = [box, &fonts, row](int index) {
                    fonts[row].family = index > 0 ? box->currentText() : QString{};
                    auto tip = box->currentText();
                    const auto missing = box->currentData(Qt::ToolTipRole).toString();
                    if (!missing.isEmpty())
                        tip += "\n" + missing;
                    if (Ink(row) != Ink::inlay_type)
                        tip += "\n" +
                               (Ink(row) == Ink::text
                                    ? ui("The text font applies to all categories without a font "
                                         "of their own. Casio BASIC uses ROM glyphs by default.")
                                    : ui("Casio BASIC uses ROM glyphs by default. Choosing a font "
                                         "overrides them for this category."));
                    box->setToolTip(tip);
                };
                family_changed(box->currentIndex());
                QObject::connect(box, &QComboBox::currentIndexChanged, page,
                                 [family_changed, refresh](int index) {
                                     family_changed(index);
                                     refresh();
                                 });
                table->setCellWidget(row, 2, box);
            }
        }
        if (textmate::font_role(Ink(row))) {
            auto* style = new QWidget(table);
            auto* buttons = new QHBoxLayout(style);
            buttons->setContentsMargins(3, 1, 3, 1);
            buttons->setSpacing(2);
            for (std::size_t i = 0; i < attributes.size(); ++i) {
                const auto attr = attributes[i];
                auto* control = new QToolButton(style);
                control->setObjectName(QStringLiteral("ink-%1-%2").arg(row).arg(letters[i]));
                control->setText(QString::fromLatin1(letters[i]));
                control->setToolTip(tips[i]);
                control->setAccessibleName(labels.at(row) + " " + tips[i]);
                control->setCheckable(true);
                control->setChecked(fonts[row].*attr);
                if (profile.builtin()) {
                    control->setAutoRaise(true);
                    control->setEnabled(false);
                    if (control->isChecked()) {
                        auto palette = control->palette();
                        palette.setColor(QPalette::Disabled, QPalette::ButtonText,
                                         palette.color(QPalette::Active, QPalette::ButtonText));
                        control->setPalette(palette);
                    }
                }
                auto font = control->font();
                font.setBold(i == 0);
                font.setItalic(i == 1);
                font.setUnderline(i == 2);
                font.setStrikeOut(i == 3);
                control->setFont(font);
                control->setMinimumWidth(26);
                QObject::connect(control, &QToolButton::toggled, page,
                                 [&fonts, row, attr, refresh](bool enabled) {
                                     fonts[row].*attr = enabled;
                                     refresh();
                                 });
                buttons->addWidget(control);
            }
            table->setCellWidget(row, 3, style);
        }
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
    QObject::connect(
        syntax, &QComboBox::currentIndexChanged, page, [&language, refresh](int index) {
            language = index == 1 ? "casio-basic" : index == 2 ? "lua" : "casio-python";
            refresh();
        });
    refresh();
    return page;
}

struct ProfileDraft {
    std::vector<Profile> profiles;
    std::vector<QString> removed;
    QSet<QString> modified;

    void save() const {
        for (const auto& profile : profiles)
            if (modified.contains(profile.ref))
                write_profile(profile);
        for (const auto& path : removed)
            trash_resource(path);
    }
};

// A single two-pane library for native themes and keyboard layouts. All
// changes are staged locally and validated before touching the user files.
class ProfileManager final : public QDialog {
    const bool editor_;
    const QString category_;
    QString language_;
    const ProgramFont glyphs_;
    ProfileDraft* pending_;
    ProfileDraft draft_;
    QListWidget* list_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QPushButton *rename_, *remove_, *create_, *save_as_, *accept_;
    QVBoxLayout* detail_;
    QWidget* page_ = nullptr;
    int index_ = -1;

    Profile& selected() {
        return draft_.profiles.at(std::size_t(index_));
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
                    draft_.modified.insert(item.ref);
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
        save_as_->setEnabled(valid);
        if (!valid)
            return;
        if (editor_) {
            page_ = theme_editor(this, selected(), language_, glyphs_);
            if (editable) {
                for (auto* box : page_->findChildren<QComboBox*>())
                    if (box->objectName().startsWith("ink-family-"))
                        connect(box, &QComboBox::currentIndexChanged, this,
                                [this] { draft_.modified.insert(selected().ref); });
                for (auto* b : page_->findChildren<QAbstractButton*>())
                    connect(b, &QAbstractButton::clicked, this,
                            [this] { draft_.modified.insert(selected().ref); });
            }
        } else {
            page_ = host_bindings_editor(this, selected().bindings, !editable);
            page_->setToolTip(editable ? ui("Click a shortcut cell, then press the desired keys.")
                                       : ui("Create a copy to edit this preset."));
        }
        detail_->addWidget(page_, 1);
    }
    void rebuild_layouts(int index) {
        const QSignalBlocker block(tree_);
        QSet<QString> collapsed;
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            const auto* heading = tree_->topLevelItem(i);
            if (!heading->isExpanded())
                collapsed.insert(heading->text(0));
        }
        tree_->clear();
        for (const auto* id : keyboard_layouts) {
            const auto title = keyboard_layout_title(QString::fromLatin1(id));
            auto* group = new QTreeWidgetItem(tree_, QStringList{title});
            group->setFlags(Qt::ItemIsEnabled);
            auto font = group->font(0);
            font.setBold(true);
            group->setFont(0, font);
            group->setExpanded(!collapsed.contains(title));
            for (int i = 0; i < int(draft_.profiles.size()); ++i) {
                const auto& profile = draft_.profiles[std::size_t(i)];
                if (profile.layout != id)
                    continue;
                auto* item = new QTreeWidgetItem(group, QStringList{profile.title()});
                item->setData(0, Qt::UserRole, i);
                item->setToolTip(0, QFileInfo(profile.ref).fileName());
                if (i == index) {
                    group->setExpanded(true);
                    tree_->setCurrentItem(item);
                }
            }
        }
        if (tree_->currentItem())
            tree_->scrollToItem(tree_->currentItem());
    }
    void rebuild(int index) {
        if (!editor_) {
            rebuild_layouts(index);
            switch_to(index);
            return;
        }
        const QSignalBlocker block(list_);
        list_->clear();
        for (const bool builtin : {true, false}) {
            auto* header = new QListWidgetItem(builtin ? ui("Built-in") : ui("User"), list_);
            header->setFlags(Qt::NoItemFlags);
            auto font = header->font();
            font.setBold(true);
            header->setFont(font);
            for (int i = 0; i < int(draft_.profiles.size()); ++i) {
                const auto& p = draft_.profiles[std::size_t(i)];
                if (p.builtin() != builtin)
                    continue;
                auto* item = new QListWidgetItem(p.title(), list_);
                item->setIcon(swatch(p.colors));
                item->setData(Qt::UserRole, i);
                item->setToolTip(QFileInfo(p.ref).fileName());
                if (i == index)
                    list_->setCurrentItem(item);
            }
        }
        switch_to(index);
    }
    QString unique_name(const QString& name, const QString& layout) const {
        QString candidate = name.left(96);
        int index = 2;
        while (std::ranges::any_of(draft_.profiles, [&](const Profile& p) {
            return p.layout == layout && p.title().compare(candidate, Qt::CaseInsensitive) == 0;
        }))
            candidate = name.left(88) + " (" + QString::number(index++) + ")";
        return candidate;
    }
    void append(Profile item) {
        item.name = unique_name(item.name, item.layout);
        auto ref = new_resource_path(category_, item.name);
        int i = 2;
        // Two pending names can normalize to the same portable filename.
        // Keep the counter ahead of any normalization or truncation.
        while (find_profile(draft_.profiles, ref))
            ref = new_resource_path(category_, QString::number(i++) + "-" + item.name);
        item.ref = ref;
        draft_.modified.insert(ref);
        clear_detail();
        draft_.profiles.push_back(std::move(item));
        rebuild(int(draft_.profiles.size()) - 1);
    }
    enum class Naming : u8 { create, rename, save_as };
    void name_dialog(Naming action) {
        if (!sync())
            return;
        const bool copy = action != Naming::rename;
        const auto title = action == Naming::create    ? ui("New…")
                           : action == Naming::save_as ? ui("Save as…")
                                                       : ui("Rename…");
        const auto initial = action == Naming::create ? QString{}
                             : copy ? unique_name(selected().title(), selected().layout)
                                    : selected().name;
        const auto name =
            input_name(this, title, ui("Name"), initial, nullptr, [&](const QString& value) {
                const auto candidate = value.trimmed();
                if (!valid_title(candidate))
                    return ui("Enter a name of up to 96 printable characters.");
                return ((!copy && candidate == selected().name) ||
                        unique_name(candidate, selected().layout) == candidate)
                           ? QString{}
                           : ui("Choose a unique name.");
            }).trimmed();
        if (name.isEmpty() || (!copy && name == selected().name))
            return;
        try {
            if (copy) {
                auto item = selected();
                if (action == Naming::create) {
                    const auto preset =
                        std::ranges::find_if(draft_.profiles, [&](const Profile& p) {
                            return p.builtin() && p.layout == item.layout;
                        });
                    if (preset != draft_.profiles.end())
                        item = *preset;
                }
                item.name = name;
                append(std::move(item));
            } else {
                selected().name = name;
                draft_.modified.insert(selected().ref);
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
            if (pending_)
                *pending_ = draft_;
            else
                draft_.save();
            accept();
        } catch (const std::exception& e) {
            warn(e);
        }
    }

  public:
    ProfileManager(QWidget* parent, const QString& layout, const QString& ref,
                   const QString& language = {}, ProgramFont glyphs = {},
                   ProfileDraft* pending = nullptr)
        : QDialog(parent), editor_(layout.isEmpty()), category_(category(editor_)),
          language_(language), glyphs_(std::move(glyphs)), pending_(pending),
          draft_(pending ? *pending : ProfileDraft{library(layout, !editor_), {}, {}}) {
        setObjectName(category_ + "-manager");
        setWindowTitle((editor_ ? ui("Editor colors") : ui("Keyboard shortcuts")) + " - Emu98");
        size_desktop_window(*this, {editor_ ? 740 : 640, 440}, {editor_ ? 940 : 845, 585});
        auto* outer = new QVBoxLayout(this);
        auto* panes = new QHBoxLayout;
        outer->addLayout(panes, 1);
        auto* left = new QVBoxLayout;
        panes->addLayout(left, 2);
        if (editor_) {
            list_ = new QListWidget(this);
            list_->setObjectName(objectName() + "-list");
            list_->setIconSize(QSize(42, 18));
            list_->setMinimumWidth(210);
            left->addWidget(list_, 1);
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
        } else {
            tree_ = new QTreeWidget(this);
            tree_->setObjectName(objectName() + "-list");
            tree_->setMinimumWidth(210);
            tree_->setHeaderHidden(true);
            tree_->setIndentation(16);
            left->addWidget(tree_, 1);
            connect(tree_, &QTreeWidget::currentItemChanged, this,
                    [this](QTreeWidgetItem* item, QTreeWidgetItem* old) {
                        if (!item || !item->parent())
                            return;
                        if (!sync()) {
                            const QSignalBlocker block(tree_);
                            tree_->setCurrentItem(old);
                            return;
                        }
                        switch_to(item->data(0, Qt::UserRole).toInt());
                    });
        }
        auto* actions = new QHBoxLayout;
        left->addLayout(actions);
        create_ = new QPushButton(ui("New…"), this);
        create_->setObjectName(objectName() + "-new");
        rename_ = new QPushButton(ui("Rename…"), this);
        save_as_ = new QPushButton(ui("Save as…"), this);
        save_as_->setObjectName(objectName() + "-save-as");
        remove_ = new QPushButton(ui("Delete"), this);
        actions->addWidget(create_);
        actions->addWidget(rename_);
        actions->addWidget(save_as_);
        actions->addWidget(remove_);
        auto* transfer = new QHBoxLayout;
        left->addLayout(transfer);
        auto* load = new QPushButton(ui("Import…"), this);
        auto* directory = new QPushButton(ui("Open directory"), this);
        transfer->addWidget(load);
        transfer->addWidget(directory);
        detail_ = new QVBoxLayout;
        panes->addLayout(detail_, editor_ ? 5 : 3);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttons->button(QDialogButtonBox::Cancel)->setText(ui("Cancel"));
        accept_ = buttons->button(QDialogButtonBox::Ok);
        accept_->setText(editor_ ? ui("Save") : pending_ ? ui("OK") : ui("Apply"));
        outer->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] { save(); });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(create_, &QPushButton::clicked, this, [this] { name_dialog(Naming::create); });
        connect(rename_, &QPushButton::clicked, this, [this] { name_dialog(Naming::rename); });
        connect(save_as_, &QPushButton::clicked, this, [this] { name_dialog(Naming::save_as); });
        connect(remove_, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, ui("Delete"), ui("Delete %1?").arg(selected().title()),
                                      QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) != QMessageBox::Yes)
                return;
            const auto target = selected().ref;
            const auto removed_layout = selected().layout;
            if (QFileInfo::exists(resource_path(target)))
                draft_.removed.push_back(target);
            draft_.modified.remove(target);
            const auto pos = index_;
            clear_detail();
            draft_.profiles.erase(draft_.profiles.begin() + pos);
            const auto fallback =
                std::ranges::find(draft_.profiles, removed_layout, &Profile::layout);
            rebuild(!editor_ && fallback != draft_.profiles.end()
                        ? int(fallback - draft_.profiles.begin())
                        : std::min(pos, int(draft_.profiles.size()) - 1));
        });
        connect(load, &QPushButton::clicked, this, [this] { import_items(); });
        connect(directory, &QPushButton::clicked, this, [this] {
            try {
                open_resource_directory(category_);
            } catch (const std::exception& e) {
                warn(e);
            }
        });
        auto item = std::ranges::find(draft_.profiles, ref, &Profile::ref);
        if (item == draft_.profiles.end() && !editor_)
            item = std::ranges::find(draft_.profiles, layout, &Profile::layout);
        rebuild(item != draft_.profiles.end() ? int(item - draft_.profiles.begin())
                : draft_.profiles.empty()     ? -1
                                              : 0);
    }
    QString current() const {
        return index_ < 0 ? QString{} : draft_.profiles[std::size_t(index_)].ref;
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
    const auto i = language == "casio-python" ? 2 : language == "lua" ? 1 : 0;
    return active().palettes[i][int(role)];
}
InkStyle ink_style(Ink role, const QString& language) {
    const auto i = language == "casio-python" ? 2 : language == "lua" ? 1 : 0;
    return active().fonts[i][int(role)];
}
EditorSelections editor_selections() {
    return active().refs;
}
void save_colors(const EditorSelections& draft) {
    const auto updated = resolve(draft);
    QSettings settings;
    for (std::size_t i = 0; i < languages.size(); ++i)
        settings.setValue(theme_key(i), updated.refs[i]);
    if (active().refs == updated.refs && active().palettes == updated.palettes &&
        active().fonts == updated.fonts)
        return;
    active() = updated;
    update_manual_colors();
    for (auto* w : QApplication::allWidgets())
        if (auto* editor = dynamic_cast<CodeEditor*>(w))
            editor->refresh_colors();
}

QPushButton* manager_button(QWidget* parent, const QString& name, const QString& title) {
    auto* button = new QPushButton(parent);
    button->setObjectName(name);
    button->setIcon(editor_icon(parent->palette(), ToolIcon::settings));
    button->setToolTip(title);
    button->setAccessibleName(title);
    button->setAutoDefault(false);
    return button;
}

QHBoxLayout* managed_choice(QComboBox* choice, QPushButton* manager, QCheckBox* option) {
    auto* row = new QHBoxLayout;
    row->setSpacing(6);
    // Native button and combo metrics differ, particularly for a two-line
    // skin picker. Size the pair together once each widget is polished.
    choice->ensurePolished();
    manager->ensurePolished();
    const int height = std::max(choice->sizeHint().height(), manager->sizeHint().height());
    choice->setFixedHeight(height);
    manager->setFixedSize(height, height);
    choice->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    choice->setMinimumWidth(12 * choice->fontMetrics().horizontalAdvance(QLatin1Char('0')));
    row->addWidget(choice, 3);
    row->addWidget(manager);
    if (option) {
        row->addSpacing(4);
        row->addWidget(option, 2);
    }
    return row;
}

void edit_colors(QFormLayout* form, EditorSelections& draft, const QString& language,
                 const std::function<ProgramFont()>& glyphs) {
    auto* page = form->parentWidget();
    std::array<QComboBox*, languages.size()> boxes{};
    constexpr std::array titles{"Casio BASIC", "Lua", "MicroPython"};
    for (std::size_t i = 0; i < languages.size(); ++i) {
        auto* box = boxes[i] = new QComboBox(page);
        box->setObjectName(QStringLiteral("editor-theme-") + languages[i]);
        box->setIconSize(QSize(42, 18));
        if (language == languages[i])
            box->setFocus();
        QObject::connect(box, &QComboBox::currentIndexChanged, page,
                         [i, box, &draft] { draft[i] = box->currentData().toString(); });
    }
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
    for (std::size_t i = 0; i < languages.size(); ++i) {
        auto* box = boxes[i];
        const auto id = QString::fromLatin1(languages[i]);
        auto* manager = manager_button(page, QStringLiteral("manage-editor-") + id,
                                       ui("Manage editor color schemes…"));
        auto* row = managed_choice(box, manager);
        form->addRow(QString::fromLatin1(titles[i]), row);
        const auto tip = ui("Use this color scheme for %1.").arg(titles[i]);
        box->setToolTip(tip);
        form->labelForField(row)->setToolTip(tip);
        QObject::connect(manager, &QPushButton::clicked, page,
                         [page, i, &draft, id, reload, glyphs] {
                             ProfileManager dialog(page, {}, draft[i], id, glyphs());
                             if (dialog.exec() == QDialog::Accepted) {
                                 draft[i] = dialog.current();
                                 reload();
                             }
                         });
    }
}

struct HotkeyDraft::Data {
    ProfileDraft draft{library({}, true), {}, {}};
    QHash<QString, QComboBox*> choices;
    QHash<QString, QWidget*> labels;
    QHash<QString, QString> initial;

    void refresh(const QString& layout, const QString& reference) {
        auto* box = choices.value(layout);
        box->clear();
        for (const auto& profile : draft.profiles)
            if (profile.layout == layout)
                box->addItem(profile.title(), profile.ref);
        if (const int index = box->findData(reference); index >= 0)
            box->setCurrentIndex(index);
    }

    void manage(const QString& layout) {
        auto* box = choices.value(layout);
        ProfileManager manager(box, layout, box->currentData().toString(), {}, {}, &draft);
        if (manager.exec() != QDialog::Accepted)
            return;
        const auto* selected = find_profile(draft.profiles, manager.current());
        for (auto it = choices.cbegin(); it != choices.cend(); ++it) {
            const auto ref = selected && selected->layout == it.key()
                                 ? selected->ref
                                 : it.value()->currentData().toString();
            refresh(it.key(), ref);
        }
    }
};

HotkeyDraft::HotkeyDraft(QFormLayout* form, const QString& active, const QString& reference)
    : data_(std::make_unique<Data>()) {
    auto* page = form->parentWidget();
    const QSettings settings;
    for (const auto* id : keyboard_layouts) {
        const auto layout = QString::fromLatin1(id);
        const auto suffix = layout == active ? QString{} : QStringLiteral("-") + layout;
        auto* box = new QComboBox(page);
        box->setObjectName(QStringLiteral("preferences-hotkeys") + suffix);
        box->setProperty("keyboardLayout", layout);
        const auto title = keyboard_layout_title(layout);
        box->setAccessibleName(title);
        auto* manager = manager_button(page, QStringLiteral("preferences-manage-hotkeys") + suffix,
                                       ui("Manage keyboard shortcuts…"));
        auto* row = managed_choice(box, manager);
        form->addRow(title, row);
        data_->labels.insert(layout, form->labelForField(row));
        data_->choices.insert(layout, box);
        data_->refresh(layout,
                       layout == active
                           ? reference
                           : settings.value(QStringLiteral("input/layout/") + layout).toString());
        data_->initial.insert(layout, box->currentData().toString());
        QObject::connect(manager, &QPushButton::clicked, page,
                         [this, layout] { data_->manage(layout); });
    }
    highlight(active);
}

HotkeyDraft::~HotkeyDraft() = default;

void HotkeyDraft::highlight(const QString& layout) {
    for (auto it = data_->labels.cbegin(); it != data_->labels.cend(); ++it) {
        auto font = it.value()->font();
        font.setBold(it.key() == layout);
        it.value()->setFont(font);
    }
}

QString HotkeyDraft::save(const QString& layout, bool remember) {
    data_->draft.save();
    QSettings settings;
    QString active;
    for (auto it = data_->choices.cbegin(); it != data_->choices.cend(); ++it) {
        const auto ref = it.value()->currentData().toString();
        if (ref == data_->initial.value(it.key()) && !data_->draft.modified.contains(ref))
            continue;
        if (it.key() == layout)
            active = ref;
        else if (remember && !ref.isEmpty())
            settings.setValue(QStringLiteral("input/layout/") + it.key(), ref);
    }
    return active;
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
                                                 keyboard_layout_ == "fx-9860-slim");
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
                const auto ref = dialog.current();
                const auto layout = hotkey_layout(ref);
                if (layout == keyboard_layout_)
                    select_hotkeys(ref, true);
                else {
                    // An inactive layout can be edited without changing the
                    // current keyboard. Apply it on the next matching skin.
                    if (!test_mode_)
                        QSettings().setValue(QStringLiteral("input/layout/") + layout, ref);
                    select_hotkeys({}, false);
                }
            } catch (const std::exception& e) {
                QMessageBox::warning(this, ui("Keyboard shortcuts"), localized_error(e.what()));
            }
        }
    });
}
} // namespace emu98::desktop
