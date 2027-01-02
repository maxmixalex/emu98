#pragma once

#include "app_settings.hpp"
#include "localization.hpp"
#include "validated_input.hpp"

#include <QDialog>
#include <QDirIterator>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QPromise>
#include <QThreadPool>
#include <array>
#include <algorithm>
#include <memory>

namespace emu98::desktop {
inline void show_folder_usage(QLabel* label, const QString& path) {
    // The folder can hold years of snapshots. Never walk it on the event loop.
    auto job = std::make_shared<QPromise<qulonglong>>();
    auto* watcher = new QFutureWatcher<qulonglong>(label);
    QObject::connect(watcher, &QFutureWatcherBase::finished, label, [label, watcher] {
        label->setText(display_size(watcher->result()));
        watcher->deleteLater();
    });
    watcher->setFuture(job->future());
    QThreadPool::globalInstance()->start([job, path] {
        job->start();
        qulonglong bytes = 0;
        QDirIterator files(path, QDir::Files | QDir::Hidden | QDir::NoSymLinks,
                           QDirIterator::Subdirectories);
        while (files.hasNext()) {
            files.next();
            bytes += qulonglong(files.fileInfo().size());
        }
        job->addResult(bytes);
        job->finish();
    });
}

class ScriptLimitDraft {
    struct Limit {
        const char* key;
        QString label;
        qulonglong value, maximum;
    };
    std::array<Limit, 4> limits_{
        {{"script/max-cycles", ui("CPU cycles"), 10'000'000'000, 1'000'000'000'000'000},
         {"script/max-instructions", ui("Lua instructions"), 10'000'000, 1'000'000'000'000'000},
         {"script/max-memory-mib", ui("Memory (MiB)"), 16, 1024},
         {"script/max-output-kib", ui("Output (KiB)"), 64, 16384}}};

  public:
    explicit ScriptLimitDraft(const AppSettings& settings) {
        for (auto& limit : limits_) {
            auto saved = settings.value(limit.key).toULongLong();
            if (saved && saved <= limit.maximum)
                limit.value = saved;
        }
    }

    void save(AppSettings& settings) const {
        for (const auto& limit : limits_)
            settings.setValue(limit.key, limit.value);
    }

    void edit(QWidget* parent) {
        QDialog dialog(parent);
        dialog.setObjectName("script-limits");
        dialog.setWindowTitle(ui("Execution limits"));
        auto* form = new QFormLayout(&dialog);
        std::array<QLineEdit*, 4> fields{};
        auto* buttons =
            new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        for (std::size_t i = 0; i < fields.size(); ++i) {
            const auto& limit = limits_[i];
            auto* box = fields[i] = new QLineEdit(QString::number(limit.value), &dialog);
            box->setObjectName(QString::fromLatin1(limit.key));
            box->setMinimumWidth(
                box->fontMetrics().horizontalAdvance(QString(20, QLatin1Char('0'))));
            auto* warning = input_warning(box);
            auto* validator = new NameValidator(
                box,
                [maximum = limit.maximum](const QString& text) {
                    const auto value = text.toULongLong();
                    return value && value <= maximum
                               ? QString{}
                               : ui("Enter an integer from 1 to %1.").arg(maximum);
                },
                InputKind::literal);
            box->setValidator(validator);
            form->addRow(limit.label, box);
            QObject::connect(box, &QLineEdit::textChanged, &dialog, [&, box, warning, validator] {
                show_input_warning(box, warning, validator->error(box->text()));
                buttons->button(QDialogButtonBox::Ok)
                    ->setEnabled(std::ranges::all_of(
                        fields, [](auto* input) { return input->hasAcceptableInput(); }));
            });
        }
        form->addRow(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted)
            for (std::size_t i = 0; i < fields.size(); ++i)
                limits_[i].value = fields[i]->text().toULongLong();
    }
};
} // namespace emu98::desktop
