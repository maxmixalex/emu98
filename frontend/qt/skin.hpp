#pragma once
#include <QByteArray>
#include <QColor>
#include <QString>

#include <vector>

namespace emu98::desktop {
struct SkinKey {
    QString key, label, role, legend;
    int row = 0, column = 0;
};
struct SkinGroup {
    int rows = 0, columns = 0;
    std::vector<SkinKey> keys;
};
struct SkinDefinition {
    QString name, profile;
    QString stylesheet;
    QRgb lcd_on = 0, lcd_off = 0, lcd_frame = 0;
    std::vector<SkinGroup> groups;
};
inline constexpr auto default_skin_path = ":/emu98/skins/graphite.e98skin";
inline constexpr auto light_skin_path = ":/emu98/skins/light.e98skin";
// Data only: no script, image, path or user-supplied stylesheet evaluation.
SkinDefinition parse_skin(const QByteArray& bytes);
SkinDefinition load_skin(const QString& path);
} // namespace emu98::desktop
