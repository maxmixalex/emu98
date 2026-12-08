#pragma once
#include <QKeySequence>
#include <QStringList>

#include <map>
#include <string>

class QKeyEvent;
class QWidget;

namespace emu98::desktop {
using HostBindings = std::map<std::string, QStringList>;
HostBindings default_host_bindings();
HostBindings load_host_bindings();
void save_host_bindings(const HostBindings& bindings);
bool valid_host_bindings(const HostBindings& bindings);
std::string host_key(const HostBindings& bindings, const QKeyEvent& event);
bool edit_host_bindings(QWidget* parent, HostBindings& bindings);
} // namespace emu98::desktop
