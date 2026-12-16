#pragma once
#include <QKeySequence>
#include <QStringList>

#include <map>
#include <string>

class QKeyEvent;
class QWidget;

namespace emu98::desktop {
using HostBindings = std::map<std::string, QStringList>;
HostBindings default_host_bindings(bool surveying = false);
HostBindings load_host_bindings(bool surveying = false);
void save_host_bindings(const HostBindings& bindings);
bool valid_host_bindings(const HostBindings& bindings);
std::string host_key(const HostBindings& bindings, const QKeyEvent& event);
QWidget* host_bindings_editor(QWidget* parent, const HostBindings& bindings);
HostBindings read_host_bindings_editor(QWidget* editor);
} // namespace emu98::desktop
