#pragma once
#include "emu98/types.hpp"
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QSize>
#include <QStringList>
#include <vector>

namespace emu98::desktop {
struct DockGroupRecipe {
    QStringList docks;
    int extent = 0;
};
struct DockAreaRecipe {
    Qt::DockWidgetArea side = Qt::NoDockWidgetArea;
    int extent = 0;
    int reserve = 0;
    std::vector<DockGroupRecipe> groups;
};
struct LayoutRecipe {
    QSize minimum, window;
    std::vector<DockAreaRecipe> areas;
};
inline std::vector<LayoutRecipe> parse_layout_recipe(const QJsonArray& variants) {
    const auto check = [](bool valid) {
        if (!valid)
            throw Fault("Invalid declarative layout recipe");
    };
    const auto number = [&](const QJsonValue& value, int lo, int hi) {
        const int n = value.toInt(-1);
        check(value.isDouble() && value.toDouble() == double(n) && n >= lo && n <= hi);
        return n;
    };
    const auto allowed = QSet<QString>{QStringLiteral("storage-dock"),
                                       QStringLiteral("registers-dock"),
                                       QStringLiteral("memory-dock"),
                                       QStringLiteral("log-dock"),
                                       QStringLiteral("disassembly-dock"),
                                       QStringLiteral("breakpoints-dock"),
                                       QStringLiteral("watchpoints-dock"),
                                       QStringLiteral("debug-control-dock"),
                                       QStringLiteral("debug-timers-dock"),
                                       QStringLiteral("debug-ports-dock"),
                                       QStringLiteral("debug-freezes-dock"),
                                       QStringLiteral("debug-variables-dock"),
                                       QStringLiteral("debug-python-dock"),
                                       QStringLiteral("debug-python-values-dock"),
                                       QStringLiteral("debug-basic-dock"),
                                       QStringLiteral("debug-symbols-dock"),
                                       QStringLiteral("debug-stack-dock"),
                                       QStringLiteral("debug-trace-dock"),
                                       QStringLiteral("debug-hardware-dock"),
                                       QStringLiteral("script-dock"),
                                       QStringLiteral("gif-dock")};
    check(!variants.isEmpty() && variants.size() <= 8);
    std::vector<LayoutRecipe> result;
    for (const auto& item : variants) {
        check(item.isObject());
        const auto obj = item.toObject();
        LayoutRecipe recipe;
        recipe.minimum = QSize(number(obj.value(QStringLiteral("min_width")), 0, 8192),
                               number(obj.value(QStringLiteral("min_height")), 0, 8192));
        if (result.empty())
            check(recipe.minimum == QSize(0, 0));
        const auto window = obj.value(QStringLiteral("window")).toArray();
        check(window.size() == 2);
        recipe.window = QSize(number(window.at(0), 240, 8192), number(window.at(1), 240, 8192));
        const auto areas = obj.value(QStringLiteral("areas"));
        check(areas.isArray() && areas.toArray().size() <= 4);
        QSet<int> sides;
        QSet<QString> used;
        for (const auto& area_value : areas.toArray()) {
            check(area_value.isObject());
            const auto area_obj = area_value.toObject();
            DockAreaRecipe area;
            const auto side = area_obj.value(QStringLiteral("side")).toString();
            if (side == QStringLiteral("left"))
                area.side = Qt::LeftDockWidgetArea;
            else if (side == QStringLiteral("right"))
                area.side = Qt::RightDockWidgetArea;
            else if (side == QStringLiteral("top"))
                area.side = Qt::TopDockWidgetArea;
            else if (side == QStringLiteral("bottom"))
                area.side = Qt::BottomDockWidgetArea;
            check(area.side != Qt::NoDockWidgetArea && !sides.contains(int(area.side)));
            sides.insert(int(area.side));
            area.extent = number(area_obj.value(QStringLiteral("size")), 100, 4096);
            if (area_obj.contains(QStringLiteral("reserve")))
                area.reserve = number(area_obj.value(QStringLiteral("reserve")), 100, 4096);
            const auto groups = area_obj.value(QStringLiteral("groups")).toArray();
            check(!groups.isEmpty() && groups.size() <= 8);
            for (const auto& group_value : groups) {
                check(group_value.isObject());
                const auto group_obj = group_value.toObject();
                DockGroupRecipe group;
                group.extent = number(group_obj.value(QStringLiteral("size")), 0, 4096);
                const auto docks = group_obj.value(QStringLiteral("docks")).toArray();
                check(!docks.isEmpty() && docks.size() <= 18);
                for (const auto& value : docks) {
                    const auto name = value.toString();
                    check(allowed.contains(name) && !used.contains(name));
                    used.insert(name);
                    group.docks.append(name);
                }
                area.groups.push_back(std::move(group));
            }
            recipe.areas.push_back(std::move(area));
        }
        result.push_back(std::move(recipe));
    }
    return result;
}
inline const LayoutRecipe& layout_variant(const std::vector<LayoutRecipe>& recipes,
                                          QSize available) {
    const LayoutRecipe* selected = &recipes.front();
    for (const auto& recipe : recipes)
        if (available.width() >= recipe.minimum.width() &&
            available.height() >= recipe.minimum.height())
            selected = &recipe;
    return *selected;
}
} // namespace emu98::desktop
