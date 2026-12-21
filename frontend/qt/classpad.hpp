#pragma once
#include <QString>

namespace emu98::desktop {
struct SkinDefinition;
void validate_classpad_skin(const SkinDefinition& skin);
bool is_classpad_size(const QString& path);
void open_classpad(const QString& path, const QString& model = {});
int test_classpad(const QString& path, const QString& capture, bool storage, const QString& model);
} // namespace emu98::desktop
