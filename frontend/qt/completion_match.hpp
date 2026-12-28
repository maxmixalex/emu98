#pragma once
#include <QStringView>

namespace emu98::desktop {
// Lower scores sort first. Keep exact matches ahead of longer names and
// prefer initials at snake_case or camelCase boundaries to interior letters.
inline int completion_score(QStringView label, QStringView query) {
    if (label == query || query.isEmpty())
        return 0;
    if (label.startsWith(query))
        return 1;
    if (label.startsWith(query, Qt::CaseInsensitive))
        return 2;
    if (query.size() < 2 || label.isEmpty() ||
        label.front().toCaseFolded() != query.front().toCaseFolded())
        return -1;
    int score = 3;
    qsizetype next = 1;
    for (qsizetype i = 1; i < query.size(); ++i) {
        const auto ch = query[i].toCaseFolded();
        auto at = next;
        while (at < label.size() && label[at].toCaseFolded() != ch)
            ++at;
        if (at >= label.size())
            return -1;
        if (at > next)
            score += label[at - 1] == '_' || label[at].isUpper() ? 1 : 4;
        next = at + 1;
    }
    return score;
}
} // namespace emu98::desktop
