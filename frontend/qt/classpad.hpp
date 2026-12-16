#pragma once
#include <QString>

namespace emu98::desktop {
bool is_classpad_size(const QString& path);
void open_classpad(const QString& path, const QString& model = {});
int test_classpad(const QString& path, const QString& capture, bool storage);
} // namespace emu98::desktop
