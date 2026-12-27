#include "import_conflicts.hpp"
#include "localization.hpp"
#include "emu98/sd_catalog.hpp"
#include <QCommandLinkButton>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QStyle>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <map>

namespace emu98::desktop {
QPixmap basic_program_icon(const QWidget& owner) {
    const auto scale = owner.devicePixelRatioF();
    QPixmap image(qRound(60 * scale), qRound(40 * scale));
    image.setDevicePixelRatio(scale);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(102, 121, 143), 1));
    p.setBrush(QColor(249, 252, 255));
    p.drawPolygon(QPolygonF{{11, 1}, {40, 1}, {49, 10}, {49, 39}, {11, 39}});
    p.drawPolyline(QPolygonF{{40, 1}, {40, 10}, {49, 10}});
    p.setPen(QPen(QColor(22, 82, 144), 2));
    p.drawPolyline(QPolygonF{{17, 6}, {21, 10}, {17, 14}});
    p.drawLine(23, 14, 31, 14);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(22, 82, 144));
    p.drawRoundedRect(QRectF(4, 18, 52, 18), 2, 2);
    auto font = owner.font();
    font.setBold(true);
    font.setPixelSize(13);
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(QRect(4, 18, 52, 18), Qt::AlignCenter, QStringLiteral("BASIC"));
    return image;
}

namespace {
enum class Destination : u8 { program, native, fat };
struct Candidate {
    QString name;
    QString origin;
    std::size_t bytes, source = 0, record = 0;
    bool existing = false;
    QTreeWidgetItem* row = nullptr;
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
    std::optional<ImportPlan> choose(QWidget& owner, std::vector<StorageFile> files) {
        const auto conflicts = std::ranges::count_if(
            groups_, [](const Group& group) { return group.size() > 1 && !group.back().existing; });
        if (!conflicts)
            return ImportPlan{std::move(files), {}};
        QDialog dialog(&owner);
        dialog.setObjectName(QStringLiteral("import-conflicts"));
        dialog.setWindowTitle(ui("Replace or skip files"));
        auto* layout = new QVBoxLayout(&dialog);
        auto* heading = new QLabel(programs() ? ui("Conflicting program names: %1").arg(conflicts)
                                              : ui("Conflicting file names: %1").arg(conflicts),
                                   &dialog);
        heading->setTextFormat(Qt::PlainText);
        auto font = heading->font();
        font.setBold(true);
        heading->setFont(font);
        layout->addWidget(heading);
        auto* summary = new QLabel(&dialog);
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
        const auto add_link = [&](const QString& id, QStyle::StandardPixmap icon,
                                  const QString& text) {
            auto* link = new QCommandLinkButton(text, shortcuts);
            link->setObjectName(id);
            link->setIcon(owner.style()->standardIcon(icon));
            link->setAutoDefault(false);
            actions->addWidget(link);
            return link;
        };
        auto* replace = add_link(QStringLiteral("conflict-replace"), QStyle::SP_ArrowRight,
                                 programs() ? ui("Replace the programs") : ui("Replace the files"));
        replace->setDescription(ui("Use the last incoming version of each item."));
        auto* skip = add_link(QStringLiteral("conflict-skip"), QStyle::SP_DialogNoButton,
                              programs() ? ui("Skip these programs") : ui("Skip these files"));
        skip->setDescription(ui("Keep the existing version or the first copy in this batch."));
        auto* compare =
            add_link(QStringLiteral("conflict-compare"), QStyle::SP_FileDialogDetailedView,
                     ui("Let me decide for each item"));
        layout->addWidget(shortcuts);
        auto* list = new QTreeWidget(&dialog);
        list->setObjectName(QStringLiteral("conflict-versions"));
        list->setHeaderLabels({ui("Name"), ui("File source"), ui("Size")});
        list->header()->setMaximumSectionSize(260);
        list->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        list->header()->setStretchLastSection(false);
        list->header()->setSectionResizeMode(1, QHeaderView::Stretch);
        list->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        list->setTextElideMode(Qt::ElideMiddle);
        list->setAlternatingRowColors(true);
        list->hide();
        layout->addWidget(list, 1);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
        layout->addWidget(buttons);
        enum class Mode : u8 { Skip, Replace, Compare };
        Mode mode = Mode::Skip;
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(replace, &QCommandLinkButton::clicked, &dialog, [&] {
            mode = Mode::Replace;
            dialog.accept();
        });
        QObject::connect(skip, &QCommandLinkButton::clicked, &dialog, &QDialog::accept);
        QObject::connect(compare, &QCommandLinkButton::clicked, &dialog, [&] {
            mode = Mode::Compare;
            shortcuts->hide();
            summary->setText(ui("Select the versions to keep. Extra copies will be renamed."));
            for (auto& group : groups_) {
                if (group.size() <= 1 || group.back().existing)
                    continue;
                auto* parent = new QTreeWidgetItem(list, {group.front().name});
                parent->setFirstColumnSpanned(true);
                parent->setFont(0, font);
                for (auto& item : group) {
                    item.row = new QTreeWidgetItem(
                        parent, {item.name, item.origin, display_size(item.bytes)});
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
        dialog.resize(470, dialog.sizeHint().height());
        if (dialog.exec() != QDialog::Accepted)
            return std::nullopt;

        ImportPlan plan;
        std::vector<ProgramSelection> records;
        for (const auto& group : groups_) {
            bool keep = false;
            for (const auto& item : group) {
                if (group.size() > 1) {
                    if (mode == Mode::Compare &&
                        (!item.row || item.row->checkState(0) != Qt::Checked))
                        continue;
                    if (mode == Mode::Skip && &item != &group.front())
                        continue;
                    if (mode == Mode::Replace && &item != &group.back())
                        continue;
                }
                if (!item.existing) {
                    const auto name = (keep ? available_name(item.name) : item.name).toStdString();
                    if (!keep && group.front().existing)
                        plan.replace.push_back(group.front().name.toStdString());
                    if (programs())
                        records.push_back({item.source, item.record, name});
                    else {
                        files[item.source].name = name;
                        plan.files.push_back(std::move(files[item.source]));
                    }
                }
                keep = true;
            }
        }
        if (!records.empty())
            plan.files.push_back(select_program_archive(files, records));
        return plan;
    }

  private:
    bool programs() const {
        return destination_ == Destination::program;
    }
    QString key(const QString& name, bool existing = false) const {
        if (destination_ == Destination::native)
            return name.toUpper();
        if (programs() || existing || names_.contains(name))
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
    QString available_name(const QString& original) {
        const auto dot = programs() ? -1 : original.lastIndexOf(QLatin1Char('.'));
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

std::optional<ImportPlan> prepare_main_import(QWidget& owner, std::vector<StorageFile> files,
                                              const QStringList& paths,
                                              std::span<const StorageFile> current) {
    Choices choices(Destination::program);
    for (const auto& file : current) {
        if (main_memory_path(file).category == "PROGRAM" && file.data.size() >= 76)
            choices.add({QString::fromStdString(file.name).chopped(4), ui("Main memory"),
                         file.data.size() - 76, 0, 0, true});
    }
    for (std::size_t i = 0; i < files.size(); ++i) {
        const auto programs = inspect_g1m_programs(files[i].data);
        for (std::size_t j = 0; j < programs.size(); ++j) {
            auto origin = QDir::toNativeSeparators(paths.at(qsizetype(i)));
            if (programs.size() > 1)
                origin += QStringLiteral(" #%1").arg(qulonglong(j + 1));
            choices.add({QString::fromStdString(programs[j].name), origin, programs[j].size, i, j});
        }
    }
    return choices.choose(owner, std::move(files));
}

std::optional<ImportPlan> prepare_storage_import(QWidget& owner, std::vector<StorageFile> files,
                                                 const QStringList& paths, bool fat,
                                                 const std::string& directory,
                                                 std::span<const UsbEntry> current) {
    Choices choices(fat ? Destination::fat : Destination::native);
    for (const auto& entry : current)
        if (entry.directory == directory && !entry.name.empty())
            choices.add(
                {QString::fromStdString(entry.name), ui("Storage memory"), entry.size, 0, 0, true});
    for (std::size_t i = 0; i < files.size(); ++i)
        choices.add({QString::fromStdString(files[i].name),
                     QDir::toNativeSeparators(paths.at(qsizetype(i))), files[i].data.size(), i});
    return choices.choose(owner, std::move(files));
}
} // namespace emu98::desktop
