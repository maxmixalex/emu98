#include "desktop_shell.hpp"
#include "localization.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QSettings>
#include <QWidget>
#include <QtMath>
#include <algorithm>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <propkey.h>
#include <propvarutil.h>
#include <map>
#include <QImage>
#include <memory>
#include <iterator>
#include <string_view>
#endif

namespace emu98::desktop {
QMargins fullscreen_overlap_margins(const QRect& client, const QRect& occluder, qreal dpr) {
    const auto overlap = client.intersected(occluder);
    if (overlap.isEmpty() || client.isEmpty() || dpr <= 0)
        return {};
    // A taskbar is an edge strip, not an arbitrary overlapping window.
    if (overlap.width() >= client.width() / 2 && overlap.height() < client.height() / 2) {
        if (overlap.bottom() == client.bottom())
            return {0, 0, 0, qCeil(overlap.height() / dpr)};
        if (overlap.top() == client.top())
            return {0, qCeil(overlap.height() / dpr), 0, 0};
    } else if (overlap.height() >= client.height() / 2 && overlap.width() < client.width() / 2) {
        if (overlap.right() == client.right())
            return {0, 0, qCeil(overlap.width() / dpr), 0};
        if (overlap.left() == client.left())
            return {qCeil(overlap.width() / dpr), 0, 0, 0};
    }
    return {};
}

#ifdef Q_OS_WIN
namespace {
constexpr wchar_t app_id[] = L"Emu98.Desktop";
bool shell_initialized = false;
bool recent_enabled = false;
// Resource index zero is the first icon. Its explicit resource ID is 100
// in emu98.rc.in. Keep it distinct from the -1 icon-count query.
constexpr int icon_resource_id = 100;
QString icon_location(const QString& exe) {
    return QStringLiteral("%1,-%2").arg(exe).arg(icon_resource_id);
}
struct DestroyNativeIcon {
    void operator()(HICON icon) const {
        DestroyIcon(icon);
    }
};
using NativeIcon = std::unique_ptr<std::remove_pointer_t<HICON>, DestroyNativeIcon>;
HICON native_icon(int size) {
    // WM_SETICON retains the handle. Do not destroy the handles supplied by Qt.
    static std::map<int, NativeIcon> icons;
    auto& entry = icons[size];
    if (!entry)
        entry.reset(static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
                                                  MAKEINTRESOURCEW(icon_resource_id), IMAGE_ICON,
                                                  size, size, LR_DEFAULTCOLOR)));
    return entry.get();
}
HICON window_icon(QWidget& window, int slot) {
    return native_icon(qRound((slot == ICON_BIG ? 32 : 16) * window.devicePixelRatioF()));
}

// A valid HICON handle can still describe a fully transparent image.
bool visible_icon(HICON icon) {
    if (!icon)
        return false;
    const auto image = QImage::fromHICON(icon);
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(image.pixel(x, y)) >= 128)
                return true;
    return false;
}

struct ComRelease {
    void operator()(IUnknown* object) const {
        if (object)
            object->Release();
    }
};
template <typename T> using ComPtr = std::unique_ptr<T, ComRelease>;
template <typename T> ComPtr<T> create_com(REFCLSID clsid, REFIID iid) {
    T* value = nullptr;
    if (FAILED(CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, iid,
                                reinterpret_cast<void**>(&value))))
        return {};
    return ComPtr<T>(value);
}
class ComApartment {
  public:
    ComApartment() : result_(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) {}
    ~ComApartment() {
        if (SUCCEEDED(result_))
            CoUninitialize();
    }
    bool available() const {
        return SUCCEEDED(result_) || result_ == RPC_E_CHANGED_MODE;
    }

  private:
    HRESULT result_;
};
QString quoted_path(const QString& path) {
    // Windows filesystem paths cannot contain a literal double quote.
    return QStringLiteral("\"%1\"").arg(QDir::toNativeSeparators(path));
}
QRect rect_from_native(const RECT& rect) {
    return {int(rect.left), int(rect.top), int(rect.right - rect.left),
            int(rect.bottom - rect.top)};
}
} // namespace
#endif

void initialize_desktop_identity() {
#ifdef Q_OS_WIN
    shell_initialized = SUCCEEDED(SetCurrentProcessExplicitAppUserModelID(app_id));
#endif
}
void initialize_desktop_shell() {
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Emu98"));
    QGuiApplication::setDesktopFileName(QStringLiteral("emu98"));
#ifdef Q_OS_WIN
    recent_enabled =
        shell_initialized && QGuiApplication::platformName() == QStringLiteral("windows");
#endif
}

// A portable executable may have no Start-menu shortcut carrying its AppID.
// Give its native window the relaunch metadata Explorer otherwise obtains from
// that shortcut. The string resource is in emu98.rc.in.
void configure_desktop_window(QWidget& window) {
#ifdef Q_OS_WIN
    if (!window.internalWinId() || QGuiApplication::platformName() != QStringLiteral("windows"))
        return;
    const auto handle = reinterpret_cast<HWND>(window.internalWinId());
    for (const int slot : {ICON_BIG, ICON_SMALL})
        if (const auto icon = window_icon(window, slot))
            SendMessageW(handle, WM_SETICON, WPARAM(slot), reinterpret_cast<LPARAM>(icon));
    if (!shell_initialized)
        return;
    const ComApartment apartment;
    if (!apartment.available())
        return;
    IPropertyStore* raw = nullptr;
    if (FAILED(SHGetPropertyStoreForWindow(handle, IID_IPropertyStore,
                                           reinterpret_cast<void**>(&raw))))
        return;
    const ComPtr<IPropertyStore> store(raw);
    const auto set_string = [&](REFPROPERTYKEY key, const QString& value) {
        PROPVARIANT property{};
        if (FAILED(InitPropVariantFromString(value.toStdWString().c_str(), &property)))
            return false;
        const auto result = store->SetValue(key, property);
        PropVariantClear(&property);
        return SUCCEEDED(result);
    };
    // Only the indirect localized display string uses an @ prefix.
    const auto exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    if (set_string(PKEY_AppUserModel_RelaunchCommand, quoted_path(exe)) &&
        set_string(PKEY_AppUserModel_RelaunchDisplayNameResource,
                   QStringLiteral("@%1,-101").arg(exe)) &&
        set_string(PKEY_AppUserModel_RelaunchIconResource, icon_location(exe))) {
        // Publish the window AppID after the other properties are ready.
        (void)set_string(PKEY_AppUserModel_ID, QString::fromWCharArray(app_id));
        (void)store->Commit();
    }
#else
    Q_UNUSED(window);
#endif
}

bool has_desktop_icons(QWidget& window) {
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName() == QStringLiteral("windows")) {
        const ComApartment apartment;
        if (!apartment.available() || !shell_initialized || !window.internalWinId())
            return false;
        PWSTR process_id = nullptr;
        if (FAILED(GetCurrentProcessExplicitAppUserModelID(&process_id)))
            return false;
        const bool correct_id = process_id && std::wstring_view(process_id) == app_id;
        CoTaskMemFree(process_id);
        if (!correct_id)
            return false;
        const auto handle = reinterpret_cast<HWND>(window.internalWinId());
        for (const int slot : {ICON_SMALL, ICON_BIG}) {
            const auto icon =
                reinterpret_cast<HICON>(SendMessageW(handle, WM_GETICON, WPARAM(slot), 0));
            if (!visible_icon(icon))
                return false;
        }
        IPropertyStore* raw = nullptr;
        if (FAILED(SHGetPropertyStoreForWindow(handle, IID_IPropertyStore,
                                               reinterpret_cast<void**>(&raw))))
            return false;
        const ComPtr<IPropertyStore> store(raw);
        const auto matches = [&](REFPROPERTYKEY key, const QString& expected) {
            PROPVARIANT value{};
            const bool ok = SUCCEEDED(store->GetValue(key, &value)) && value.vt == VT_LPWSTR &&
                            value.pwszVal && QString::fromWCharArray(value.pwszVal) == expected;
            PropVariantClear(&value);
            return ok;
        };
        const auto exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        if (!matches(PKEY_AppUserModel_ID, QString::fromWCharArray(app_id)) ||
            !matches(PKEY_AppUserModel_RelaunchCommand, quoted_path(exe)) ||
            !matches(PKEY_AppUserModel_RelaunchDisplayNameResource,
                     QStringLiteral("@%1,-101").arg(exe)) ||
            !matches(PKEY_AppUserModel_RelaunchIconResource, icon_location(exe)))
            return false;
        for (const int index : {0, -icon_resource_id}) {
            HICON large_handle = nullptr, small_handle = nullptr;
            ExtractIconExW(exe.toStdWString().c_str(), index, &large_handle, &small_handle, 1);
            const NativeIcon big_icon(large_handle);
            const NativeIcon small_icon(small_handle);
            if (!visible_icon(big_icon.get()) || !visible_icon(small_icon.get()))
                return false;
        }
        for (const int size : {16, 24, 32, 48, 64, 96, 256})
            if (!visible_icon(native_icon(size)))
                return false;
        return true;
    }
#endif
    return !window.windowIcon().isNull();
}

void clear_desktop_window(QWidget& window) {
#ifdef Q_OS_WIN
    if (!shell_initialized || !window.internalWinId() ||
        QGuiApplication::platformName() != QStringLiteral("windows"))
        return;
    const ComApartment apartment;
    if (!apartment.available())
        return;
    IPropertyStore* raw = nullptr;
    if (FAILED(SHGetPropertyStoreForWindow(reinterpret_cast<HWND>(window.internalWinId()),
                                           IID_IPropertyStore, reinterpret_cast<void**>(&raw))))
        return;
    const ComPtr<IPropertyStore> store(raw);
    PROPVARIANT empty{};
    for (const auto* key :
         {&PKEY_AppUserModel_ID, &PKEY_AppUserModel_RelaunchCommand,
          &PKEY_AppUserModel_RelaunchDisplayNameResource, &PKEY_AppUserModel_RelaunchIconResource})
        (void)store->SetValue(*key, empty);
    (void)store->Commit();
#else
    Q_UNUSED(window);
#endif
}

void publish_recent_roms(const QStringList& paths, const QString& opened) {
#ifdef Q_OS_WIN
    if (!recent_enabled)
        return;
    const ComApartment apartment;
    if (!apartment.available())
        return;
    auto destinations =
        create_com<ICustomDestinationList>(CLSID_DestinationList, IID_ICustomDestinationList);
    if (!destinations || FAILED(destinations->SetAppID(app_id)))
        return;
    QSettings settings;
    const auto excluded_key = QStringLiteral("shell/removedRecentRoms");
    if (paths.isEmpty()) {
        settings.remove(excluded_key);
        (void)destinations->DeleteList(app_id);
        return;
    }
    UINT destination_slots = 0;
    IObjectArray* removed_raw = nullptr;
    if (FAILED(destinations->BeginList(&destination_slots, IID_IObjectArray,
                                       reinterpret_cast<void**>(&removed_raw))))
        return;
    const ComPtr<IObjectArray> removed(removed_raw);
    auto excluded = settings.value(excluded_key).toStringList();
    UINT removed_count = 0;
    if (removed && SUCCEEDED(removed->GetCount(&removed_count))) {
        for (UINT i = 0; i < removed_count; ++i) {
            IShellLinkW* old_raw = nullptr;
            if (FAILED(removed->GetAt(i, IID_IShellLinkW, reinterpret_cast<void**>(&old_raw))))
                continue;
            const ComPtr<IShellLinkW> old(old_raw);
            wchar_t args[32768]{};
            if (SUCCEEDED(old->GetArguments(args, int(std::size(args)))))
                if (const auto argument = QString::fromWCharArray(args);
                    !excluded.contains(argument, Qt::CaseInsensitive))
                    excluded.append(argument);
        }
    }
    // A shell removal stays effective across updates, but explicitly opening
    // that ROM again restores it to the recent list.
    if (!opened.isEmpty()) {
        const auto argument = quoted_path(opened);
        excluded.removeIf(
            [&](const auto& value) { return value.compare(argument, Qt::CaseInsensitive) == 0; });
    }
    QStringList current;
    for (const auto& path : paths)
        current.append(quoted_path(path));
    excluded.removeIf(
        [&](const auto& value) { return !current.contains(value, Qt::CaseInsensitive); });
    settings.setValue(excluded_key, excluded);
    auto collection =
        create_com<IObjectCollection>(CLSID_EnumerableObjectCollection, IID_IObjectCollection);
    if (!collection) {
        (void)destinations->AbortList();
        return;
    }
    const auto exe =
        QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
    UINT count = 0;
    for (const auto& path : paths) {
        if (count >= destination_slots)
            break;
        if (!QFileInfo(path).isFile())
            continue;
        const auto args = quoted_path(path);
        if (excluded.contains(args, Qt::CaseInsensitive))
            continue;
        auto link = create_com<IShellLinkW>(CLSID_ShellLink, IID_IShellLinkW);
        if (!link || FAILED(link->SetPath(exe.c_str())) ||
            FAILED(link->SetArguments(args.toStdWString().c_str())) ||
            FAILED(link->SetDescription(path.toStdWString().c_str())))
            continue;
        (void)link->SetIconLocation(exe.c_str(), 0);
        IPropertyStore* properties_raw = nullptr;
        if (FAILED(link->QueryInterface(IID_IPropertyStore,
                                        reinterpret_cast<void**>(&properties_raw))))
            continue;
        const ComPtr<IPropertyStore> properties(properties_raw);
        PROPVARIANT title{};
        const auto name = QFileInfo(path).fileName().toStdWString();
        if (FAILED(InitPropVariantFromString(name.c_str(), &title)))
            continue;
        const HRESULT title_result = properties->SetValue(PKEY_Title, title);
        PropVariantClear(&title);
        if (FAILED(title_result) || FAILED(properties->Commit()))
            continue;
        if (SUCCEEDED(collection->AddObject(link.get())))
            ++count;
    }
    // Do not bypass Explorer's privacy or policy restrictions on recent items.
    if (count && FAILED(destinations->AppendCategory(ui("Recent").toStdWString().c_str(),
                                                     collection.get()))) {
        (void)destinations->AbortList();
        return;
    }
    if (FAILED(destinations->CommitList()))
        (void)destinations->AbortList();
#else
    Q_UNUSED(paths);
    Q_UNUSED(opened);
    // XDG desktops do not share a dynamic per-application taskbar Jump List API.
#endif
}

QMargins fullscreen_taskbar_margins(QWidget& window) {
#ifdef Q_OS_WIN
    if (!window.isFullScreen() || !window.isVisible() || !window.windowHandle() ||
        QGuiApplication::platformName() != QStringLiteral("windows"))
        return {};
    const auto handle = reinterpret_cast<HWND>(window.winId());
    RECT client_rect{};
    POINT origin{};
    if (!GetClientRect(handle, &client_rect) || !ClientToScreen(handle, &origin))
        return {};
    const auto client = rect_from_native(client_rect).translated(int(origin.x), int(origin.y));
    QMargins result;
    // Z-order matters: a visible taskbar *behind* fullscreen does not obscure it.
    for (HWND above = GetWindow(handle, GW_HWNDPREV); above;
         above = GetWindow(above, GW_HWNDPREV)) {
        wchar_t name[64]{};
        if (!IsWindowVisible(above) || !GetClassNameW(above, name, int(std::size(name))))
            continue;
        const std::wstring_view type(name);
        if (type != L"Shell_TrayWnd" && type != L"Shell_SecondaryTrayWnd")
            continue;
        RECT rect{};
        if (!GetWindowRect(above, &rect))
            continue;
        const auto margin =
            fullscreen_overlap_margins(client, rect_from_native(rect), window.devicePixelRatioF());
        result = {std::max(result.left(), margin.left()), std::max(result.top(), margin.top()),
                  std::max(result.right(), margin.right()),
                  std::max(result.bottom(), margin.bottom())};
    }
    return result;
#else
    Q_UNUSED(window);
    return {};
#endif
}
} // namespace emu98::desktop
