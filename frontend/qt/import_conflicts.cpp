#include "import_conflicts.hpp"
#include "localization.hpp"
#include "emu98/sd_catalog.hpp"
#include <QPushButton>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QHeaderView>
#include <QLabel>
#include <QStyle>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <map>

namespace emu98::desktop {
// QCommandLinkButton uses its own Windows font and animated text
// colours. Keep the application's font and a matched foreground and
// background from the same palette on hover, focus and keyboard press.
QPushButton* choice_link(QVBoxLayout* actions, const QString& id, QStyle::StandardPixmap icon,
                         const QString& text, const QString& description) {
    auto* link = new QPushButton(actions->parentWidget());
    link->setObjectName(id);
    link->setText(description.isEmpty() ? text : text + QLatin1Char('\n') + description);
    link->setIcon(link->style()->standardIcon(icon));
    link->setIconSize(QSize(24, 24));
    link->setAutoDefault(false);
    link->setMinimumHeight(46);
    link->setStyleSheet(QStringLiteral(
        "QPushButton { text-align: left; padding: 8px; border: 1px solid transparent; "
        "background-color: palette(base); color: palette(text); } "
        "QPushButton:focus { border-color: palette(highlight); } "
        "QPushButton:hover, QPushButton:pressed { "
        "border-color: palette(highlight); background-color: palette(highlight); "
        "color: palette(highlighted-text); }"));
    actions->addWidget(link);
    return link;
}

QTreeWidget* choice_files(QWidget* parent, bool show_status) {
    auto* list = new QTreeWidget(parent);
    list->setObjectName(QStringLiteral("conflict-versions"));
    QStringList labels{ui("Name"), ui("File source"), ui("Size")};
    if (show_status)
        labels.append(ui("Status"));
    list->setHeaderLabels(labels);
    list->header()->setMaximumSectionSize(260);
    list->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    list->header()->setStretchLastSection(false);
    list->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    list->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    list->setTextElideMode(Qt::ElideMiddle);
    list->setAlternatingRowColors(true);
    if (show_status)
        list->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    return list;
}

namespace {
enum class Destination : u8 { program, native, fat, fixed };
struct Candidate {
    QString name;
    QString origin;
    u64 bytes;
    std::size_t source = 0, record = 0;
    bool existing = false;
    bool folder = false;
    QTreeWidgetItem* row = nullptr;
};
struct Selected {
    std::size_t source, record;
    QString name;
    std::optional<std::size_t> replaced;
    QString previous;
};
using Group = std::vector<Candidate>;

// The first candidate is the destination, or the first input if the name
// occurs only within the batch. Present every other input in source order.
class Choices {
  public:
    explicit Choices(Destination destination) : destination_(destination) {}
    void add(Candidate candidate) {
        const auto k = key(candidate.name, candidate.existing);
        auto [it, inserted] = names_.emplace(k, groups_.size());
        if (inserted)
            groups_.emplace_back();
        groups_[it->second].push_back(std::move(candidate));
    }
    std::optional<std::vector<Selected>> select(QWidget& owner) {
        const auto conflicts = count_conflicts();
        std::vector<Selected> selected;
        if (!conflicts) {
            for (const auto& group : groups_)
                for (const auto& item : group)
                    if (!item.existing)
                        selected.push_back({item.source, item.record, item.name, {}, {}});
            return selected;
        }
        const bool fixed = destination_ == Destination::fixed;
        const bool folders = std::ranges::all_of(groups_, [](const Group& group) {
            return group.size() == 1 || group.back().existing || group.back().folder;
        });
        const bool mixed = std::ranges::any_of(groups_, [](const Group& group) {
            return !group.back().existing && std::ranges::any_of(group, [&](const Candidate& c) {
                return c.folder != group.front().folder;
            });
        });
        QDialog dialog(&owner);
        dialog.setObjectName(QStringLiteral("import-conflicts"));
        dialog.setWindowTitle(fixed     ? ui("Name conflict")
                              : folders ? ui("Merge or skip folders")
                                        : ui("Replace or skip files"));
        auto* layout = new QVBoxLayout(&dialog);
        auto* heading = new QLabel(fixed        ? ui("Name conflict")
                                   : folders    ? ui("Conflicting folder names: %1").arg(conflicts)
                                   : programs() ? ui("Conflicting program names: %1").arg(conflicts)
                                                : ui("Conflicting file names: %1").arg(conflicts),
                                   &dialog);
        heading->setTextFormat(Qt::PlainText);
        auto font = heading->font();
        font.setBold(true);
        heading->setFont(font);
        layout->addWidget(heading);
        auto* summary = new QLabel(&dialog);
        summary->setObjectName(QStringLiteral("conflict-summary"));
        summary->setTextFormat(Qt::PlainText);
        summary->setWordWrap(true);
        QStringList names;
        for (const auto& group : groups_)
            if (group.size() > 1 && !group.back().existing)
                names << group.front().name;
        summary->setText(names.mid(0, 4).join(QStringLiteral(", ")) +
                         (names.size() > 4 ? QStringLiteral("…") : QString{}));
        layout->addWidget(summary);
        auto* shortcuts = new QWidget(&dialog);
        auto* actions = new QVBoxLayout(shortcuts);
        actions->setContentsMargins(0, 0, 0, 0);
        auto* replace =
            choice_link(actions, QStringLiteral("conflict-replace"), QStyle::SP_ArrowRight,
                        fixed        ? ui("Replace")
                        : folders    ? ui("Merge the folders")
                        : programs() ? ui("Replace the programs")
                                     : ui("Replace the files"),
                        folders ? ui("Keep existing files and review conflicts inside.")
                                : ui("Use the last incoming version of each item."));
        replace->setVisible(!mixed);
        auto* skip =
            choice_link(actions, QStringLiteral("conflict-skip"), QStyle::SP_DialogNoButton,
                        fixed        ? ui("Skip")
                        : folders    ? ui("Skip these folders")
                        : programs() ? ui("Skip these programs")
                                     : ui("Skip these files"),
                        ui("Keep the existing version or the first copy in this batch."));
        auto* duplicate =
            choice_link(actions, QStringLiteral("conflict-copy"),
                        folders ? QStyle::SP_DirIcon : QStyle::SP_FileIcon, ui("Create copies"),
                        ui("Keep all versions and rename the extra copies."));
        duplicate->setIcon(QIcon::fromTheme(QStringLiteral("edit-copy"), duplicate->icon()));
        duplicate->setVisible(!fixed);
        auto* compare =
            choice_link(actions, QStringLiteral("conflict-compare"),
                        QStyle::SP_FileDialogDetailedView, ui("Let me decide for each item"));
        layout->addWidget(shortcuts);
        auto* list = choice_files(&dialog);
        if (fixed)
            QObject::connect(list, &QTreeWidget::itemChanged, &dialog,
                             [list](QTreeWidgetItem* item, int column) {
                                 if (column != 0 || !item->parent() ||
                                     item->checkState(0) != Qt::Checked)
                                     return;
                                 const QSignalBlocker blocker(list);
                                 auto* parent = item->parent();
                                 for (int i = 0; i < parent->childCount(); ++i) {
                                     auto* other = parent->child(i);
                                     if (other != item && other->checkState(0) == Qt::Checked)
                                         other->setCheckState(0, Qt::Unchecked);
                                 }
                             });
        list->hide();
        layout->addWidget(list, 1);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
        layout->addWidget(buttons);
        enum class Mode : u8 { Skip, Replace, Compare, Copy };
        Mode mode = Mode::Skip;
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(duplicate, &QPushButton::clicked, &dialog, [&] {
            mode = Mode::Copy;
            dialog.accept();
        });
        QObject::connect(replace, &QPushButton::clicked, &dialog, [&] {
            mode = Mode::Replace;
            dialog.accept();
        });
        QObject::connect(skip, &QPushButton::clicked, &dialog, &QDialog::accept);
        QObject::connect(compare, &QPushButton::clicked, &dialog, [&] {
            mode = Mode::Compare;
            shortcuts->hide();
            summary->setText(
                fixed
                    ? ui("Select the records to replace. Their names are fixed by the calculator.")
                    : ui("Select the versions to keep. Extra copies will be renamed."));
            for (auto& group : groups_) {
                if (group.size() <= 1 || group.back().existing)
                    continue;
                auto* parent = new QTreeWidgetItem(list, {group.front().name});
                parent->setFirstColumnSpanned(true);
                parent->setFont(0, font);
                for (auto& item : group) {
                    item.row = new QTreeWidgetItem(
                        parent, {item.name, item.origin,
                                 item.folder ? ui("Folder") : display_size(item.bytes)});
                    if (fixed && item.existing)
                        continue;
                    item.row->setToolTip(0, item.name);
                    item.row->setToolTip(1, item.origin);
                    item.row->setCheckState(0,
                                            &item == &group.front() ? Qt::Checked : Qt::Unchecked);
                }
                parent->setExpanded(true);
            }
            buttons->addButton(QDialogButtonBox::Ok);
            list->show();
            list->setFocus();
            dialog.resize(610, 410);
        });
        skip->setFocus();
        dialog.resize(std::max(470, dialog.sizeHint().width()), dialog.sizeHint().height());
        if (dialog.exec() != QDialog::Accepted)
            return std::nullopt;

        for (const auto& group : groups_) {
            bool keep = false;
            // Every source folder contributes its children when merging,
            // even when the only collision is within the clipboard.
            const bool merge = mode == Mode::Replace && group.front().folder;
            for (const auto& item : group) {
                if (group.size() > 1) {
                    if (mode == Mode::Compare &&
                        (!item.row || item.row->checkState(0) != Qt::Checked))
                        continue;
                    if (mode == Mode::Skip && &item != &group.front())
                        continue;
                    if (mode == Mode::Replace && !merge && &item != &group.back())
                        continue;
                }
                if (!item.existing) {
                    const auto& first = group.front();
                    const bool collision = group.size() > 1 && first.existing;
                    const bool copy =
                        !merge && (keep || (collision && first.folder != item.folder));
                    const auto name = copy    ? available_name(item.name, item.folder)
                                      : merge ? first.name
                                              : item.name;
                    std::optional<std::size_t> replacement;
                    if (!copy && collision)
                        replacement = first.source;
                    selected.push_back({item.source, item.record, name, replacement, first.name});
                }
                keep = true;
            }
        }
        return selected;
    }
    std::optional<ImportPlan> choose(QWidget& owner, std::vector<StorageFile> files) {
        if (!count_conflicts()) {
            const auto count = std::ranges::count_if(
                groups_, [](const Group& group) { return !group.back().existing; });
            return ImportPlan{std::move(files), {}, std::size_t(count)};
        }
        const auto selection = select(owner);
        if (!selection)
            return std::nullopt;
        ImportPlan plan;
        plan.items = selection->size();
        std::vector<ProgramSelection> records;
        for (const auto& item : *selection) {
            if (item.replaced)
                plan.replace.push_back(item.previous.toStdString());
            if (programs())
                records.push_back({item.source, item.record, item.name.toStdString()});
            else {
                files[item.source].name = item.name.toStdString();
                plan.files.push_back(std::move(files[item.source]));
            }
        }
        if (!records.empty())
            plan.files.push_back(select_program_archive(files, records));
        return plan;
    }

  private:
    qsizetype count_conflicts() const {
        return std::ranges::count_if(
            groups_, [](const Group& group) { return group.size() > 1 && !group.back().existing; });
    }
    bool programs() const {
        return destination_ == Destination::program;
    }
    QString key(const QString& name, bool existing = false) const {
        if (destination_ == Destination::native)
            return name.toUpper();
        if (programs() || destination_ == Destination::fixed || existing || names_.contains(name))
            return name;
        // The FAT editor folds one UTF-16 code unit at a time. A Unicode
        // uppercase expansion could incorrectly merge e.g. ß and SS.
        const auto incoming = name.toStdU16String();
        for (const auto& entry : names_)
            if (entry.first.size() == name.size() &&
                same_fat_name(entry.first.toStdU16String(), incoming))
                return entry.first;
        return name;
    }
    QString available_name(const QString& original, bool folder) {
        const auto dot = programs() || folder ? -1 : original.lastIndexOf(QLatin1Char('.'));
        const QString extension = dot > 0 ? original.mid(dot) : QString{};
        const auto stem = original.chopped(extension.size());
        const bool fat = destination_ == Destination::fat;
        const qsizetype limit = fat ? 255 - extension.size() : 8;
        for (int i = 2; i < 10000; ++i) {
            const auto suffix = (fat ? QStringLiteral(" (%1)") : QStringLiteral("_%1")).arg(i);
            if (limit <= suffix.size())
                break;
            auto prefix = stem.left(limit - suffix.size());
            if (!prefix.isEmpty() && prefix.back().isHighSurrogate())
                prefix.chop(1);
            const auto name = prefix + suffix + extension;
            if (names_.emplace(key(name), groups_.size()).second)
                return name;
        }
        throw Fault(ui("Cannot create a unique name for %1.").arg(original).toStdString());
    }
    Destination destination_;
    std::map<QString, std::size_t> names_;
    std::vector<Group> groups_;
};
} // namespace

std::optional<std::vector<CopyChoice>> resolve_copy_names(QWidget& owner, NameRules rules,
                                                          std::span<const CopyName> incoming,
                                                          std::span<const CopyName> existing) {
    Choices choices(rules == NameRules::native  ? Destination::native
                    : rules == NameRules::fixed ? Destination::fixed
                                                : Destination::fat);
    const auto add = [&](std::span<const CopyName> entries, bool current) {
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto& item = entries[i];
            choices.add({item.name, item.origin, item.bytes, i, 0, current, item.folder});
        }
    };
    add(existing, true);
    add(incoming, false);
    auto selected = choices.select(owner);
    if (!selected)
        return std::nullopt;
    std::vector<CopyChoice> result;
    for (const auto& item : *selected)
        result.push_back({item.source, item.name, item.replaced});
    return result;
}

bool is_main_archive(const QString& path) {
    const auto ext = path.right(4).toLower();
    return ext == QStringLiteral(".g1m") || ext == QStringLiteral(".g1r") ||
           ext == QStringLiteral(".g2m") || ext == QStringLiteral(".g2r");
}

QString g1m_category(const G1mRecord& record) {
    if (record.type == 1)
        return QStringLiteral("PROGRAM");
    if (record.group == "LIST ANS")
        return QStringLiteral("LIST");
    if (record.type == 5 && record.name.size() >= 6 && record.name.substr(1, 4) == "LIST")
        return QStringLiteral("LIST");
    auto category = QString::fromStdString(record.group);
    for (auto prefix : {"MAT ", "VCT ", "STRING ", "CAPT ", "PICTURE ", "V-WIN ", "S-SHEET "})
        if (record.group.starts_with(prefix))
            return category.section(' ', 0, 0);
    return category;
}

QString g1m_label(const G1mRecord& record) {
    auto id = QString::fromStdString(record.name);
    if (record.type == 1 || record.folder == "$GLOBAL")
        return id;
    if (record.folder.starts_with('@'))
        return QString::fromStdString(record.folder) + QLatin1Char('/') + id;
    if (record.group == "LIST ANS" || record.group == "EQUATION")
        return record.group == "LIST ANS" ? QStringLiteral("LIST ANS") : id;
    if (record.type == 5 && id.mid(1, 4) == QStringLiteral("LIST"))
        return QStringLiteral("LIST %1 (FILE %2)").arg(id.mid(5), id.left(1));
    if (record.type == 2 || record.name == "VWIN" || record.name.starts_with("STATV"))
        return id;
    return QString::fromStdString(record.group);
}

std::optional<ImportPlan> prepare_main_import(QWidget& owner, std::vector<StorageFile> files,
                                              const QStringList& paths,
                                              std::span<const StorageFile> current) {
    Choices choices(Destination::program);
    Choices fixed(Destination::fixed);
    bool has_fixed = false;
    for (const auto& file : current) {
        if (!editable_g1m_file(file))
            continue;
        const auto records = inspect_g1m_records(file.data);
        for (const auto& record : records)
            (record.type == 1 ? choices : fixed)
                .add({g1m_label(record), ui("Main memory"), record.size, 0, 0, true});
    }
    // These two slots always exist, including when GIII is displaying its
    // RAM catalog before the first USB connection.
    fixed.add({QStringLiteral("ALPHAMEM"), ui("Main memory"), 696, 0, 0, true});
    fixed.add({QStringLiteral("SETUP"), ui("Main memory"), 100, 0, 0, true});
    std::vector<std::vector<G1mRecord>> sources;
    for (std::size_t i = 0; i < files.size(); ++i) {
        const auto& records = sources.emplace_back(inspect_g1m_records(files[i].data));
        for (std::size_t j = 0; j < records.size(); ++j) {
            auto origin = QDir::toNativeSeparators(paths.at(qsizetype(i)));
            if (records.size() > 1)
                origin += QStringLiteral(" #%1").arg(qulonglong(j + 1));
            if (records[j].type != 1)
                has_fixed = true;
            (records[j].type == 1 ? choices : fixed)
                .add({g1m_label(records[j]), origin, records[j].size, i, j});
        }
    }
    if (!has_fixed)
        return choices.choose(owner, std::move(files));
    // Only programs can be renamed. Other data has a fixed slot.
    ImportPlan plan;
    std::vector<ProgramSelection> selection;
    for (auto* picker : {&choices, &fixed}) {
        const auto picks = picker->select(owner);
        if (!picks)
            return std::nullopt;
        for (const auto& item : *picks) {
            if (item.replaced)
                plan.replace.push_back(item.previous.toStdString());
            const auto& source = sources[item.source][item.record];
            selection.push_back({item.source, item.record,
                                 source.type == 1 ? item.name.toStdString() : source.name});
        }
    }
    plan.items = selection.size();
    if (!selection.empty())
        plan.files.push_back(select_program_archive(files, selection));
    return plan;
}

std::optional<ImportPlan> prepare_storage_import(QWidget& owner, std::vector<StorageFile> files,
                                                 const QStringList& paths, bool fat,
                                                 const std::string& directory,
                                                 std::span<const UsbEntry> current) {
    Choices choices(fat ? Destination::fat : Destination::native);
    for (const auto& entry : current) {
        if (entry.directory == directory && !entry.name.empty())
            choices.add(
                {QString::fromStdString(entry.name), ui("Storage memory"), entry.size, 0, 0, true});
        if (entry.name.empty()) {
            auto path = QString::fromStdString(entry.directory);
            if (!path.isEmpty() && path.section('/', 0, -2) == QString::fromStdString(directory))
                choices.add({path.section('/', -1), ui("Storage memory"), 0, 0, 0, true, true});
        }
    }
    for (std::size_t i = 0; i < files.size(); ++i)
        choices.add({QString::fromStdString(files[i].name),
                     QDir::toNativeSeparators(paths.at(qsizetype(i))), files[i].data.size(), i});
    return choices.choose(owner, std::move(files));
}
} // namespace emu98::desktop
