#include "desktop_shell.hpp"
#include "localization.hpp"
#include <QCoreApplication>
#include <QEvent>
#include <QRegularExpression>
#include <QVariant>
#include <QDir>
#include <QFileInfo>
#include <QApplication>
#include <QGuiApplication>
#include <QPainter>
#include <QIcon>
#include "app_settings.hpp"
#include <QScreen>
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
void install_window_titles() {
    // Menu commands keep their ellipsis, including after a language change.
    class TitleFilter final : public QObject {
      public:
        using QObject::QObject;
        bool eventFilter(QObject* object, QEvent* event) override {
            if (event->type() != QEvent::WindowTitleChange && event->type() != QEvent::Show)
                return false;
            auto* window = qobject_cast<QWidget*>(object);
            if (!window || !window->isWindow())
                return false;
            static const QRegularExpression suffix(
                QStringLiteral(R"((?:…|\.{3})(?=\s*(?:$| - )))"));
            auto text = window->windowTitle();
            if (text.contains(suffix))
                window->setWindowTitle(text.remove(suffix));
            return false;
        }
    };
    auto* app = QCoreApplication::instance();
    app->installEventFilter(new TitleFilter(app));
}

void size_desktop_window(QWidget& window, QSize minimum, QSize preferred) {
    // Use logical pixels on the owner's monitor. Leave space for the native
    // window frame even on small screens with a high desktop scale factor.
    const auto* screen = window.parentWidget() ? window.parentWidget()->screen() : window.screen();
    const auto available =
        (screen->availableGeometry().size() - QSize(40, 64)).expandedTo(QSize(1, 1));
    window.setMinimumSize(minimum.expandedTo(window.minimumSizeHint()).boundedTo(available));
    window.resize(preferred.expandedTo(window.minimumSize()).boundedTo(available));
}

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
bool recent_enabled = false;
// Resource index zero is the first icon. Its explicit resource ID is 100
// in emu98.rc.in. Keep it distinct from the -1 icon-count query.
constexpr int icon_resource_id = 100;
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

void initialize_desktop_shell() {
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Emu98"));
#ifdef Q_OS_WIN
    recent_enabled = QGuiApplication::platformName() == QStringLiteral("windows");
#else
    QGuiApplication::setDesktopFileName(QStringLiteral("emu98"));
#endif
}

// A portable install has no registered shortcut. Let Windows use the running
// executable's identity, FileDescription and first icon for its taskbar group.
// A separate window AppID would override that choice and request a synthetic
// relaunch shortcut even when the user hasn't pinned anything.
void configure_desktop_window(QWidget& window) {
#ifdef Q_OS_WIN
    if (!window.internalWinId() || QGuiApplication::platformName() != QStringLiteral("windows"))
        return;
    const auto handle = reinterpret_cast<HWND>(window.internalWinId());
    for (const int slot : {ICON_BIG, ICON_SMALL})
        if (const auto icon = window_icon(window, slot))
            SendMessageW(handle, WM_SETICON, WPARAM(slot), reinterpret_cast<LPARAM>(icon));
#else
    Q_UNUSED(window);
#endif
}

bool has_desktop_icons(QWidget& window) {
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName() == QStringLiteral("windows")) {
        const ComApartment apartment;
        if (!apartment.available() || !window.internalWinId())
            return false;
        const auto handle = reinterpret_cast<HWND>(window.internalWinId());
        for (const int slot : {ICON_SMALL, ICON_BIG}) {
            const auto icon =
                reinterpret_cast<HICON>(SendMessageW(handle, WM_GETICON, WPARAM(slot), 0));
            if (!visible_icon(icon))
                return false;
        }
        // Check the installed executable through the Shell, independently
        // of both Qt and the WM_GETICON result above.
        const auto exe =
            QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
        for (const UINT mode : {UINT(SHGFI_SMALLICON), UINT(SHGFI_LARGEICON)}) {
            SHFILEINFOW info{};
            if (!SHGetFileInfoW(exe.c_str(), 0, &info, UINT(sizeof(info)), SHGFI_ICON | mode))
                return false;
            const NativeIcon shell_icon(info.hIcon);
            if (!visible_icon(shell_icon.get()))
                return false;
        }
        for (const int index : {0, -icon_resource_id}) {
            HICON large_handle = nullptr, small_handle = nullptr;
            ExtractIconExW(exe.c_str(), index, &large_handle, &small_handle, 1);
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

void set_taskbar_busy(QWidget& window, bool busy) {
    if (window.property("emu98-recording").toBool() == busy)
        return;
    window.setProperty("emu98-recording", busy);
#ifdef Q_OS_WIN
    const ComApartment apartment;
    if (!apartment.available())
        return;
    auto bar = create_com<ITaskbarList3>(CLSID_TaskbarList, IID_ITaskbarList3);
    if (bar && SUCCEEDED(bar->HrInit()))
        bar->SetProgressState(reinterpret_cast<HWND>(window.winId()),
                              busy ? TBPF_INDETERMINATE : TBPF_NOPROGRESS);
#else
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    // Badges belong to the application on macOS and supported Linux desktop
    // shells. Stopping one calculator must not clear another one's badge.
    qint64 active = 0;
    for (const auto* widget : QApplication::topLevelWidgets())
        if (widget->property("emu98-recording").toBool())
            ++active;
    qGuiApp->setBadgeNumber(active);
#endif
#if defined(Q_OS_LINUX) || QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
    // Also mark each window on desktops that use the window icon directly
    // and do not provide an application badge service.
    if (busy) {
        const auto original = window.windowIcon();
        window.setProperty("emu98-idle-icon", original);
        QIcon marked;
        for (int edge : {16, 24, 32, 48, 64, 128, 256}) {
            auto image = original.pixmap(edge, edge);
            if (image.isNull())
                continue;
            QPainter painter(&image);
            const qreal size = image.width() / image.devicePixelRatio();
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(Qt::white, size / 20));
            painter.setBrush(QColor(218, 47, 56));
            painter.drawEllipse(QPointF(size * 0.75, size * 0.25), size * 0.2, size * 0.2);
            painter.end();
            marked.addPixmap(image);
        }
        if (!marked.isNull())
            window.setWindowIcon(marked);
    } else {
        window.setWindowIcon(window.property("emu98-idle-icon").value<QIcon>());
        window.setProperty("emu98-idle-icon", {});
    }
#endif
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
    // BeginList infers the same application identity Explorer assigned to
    // this process. Keep recent ROMs attached to the running executable.
    if (!destinations)
        return;
    AppSettings settings;
    const auto excluded_key = QStringLiteral("shell/removedRecentRoms");
    UINT destination_slots = 0;
    IObjectArray* removed_raw = nullptr;
    if (FAILED(destinations->BeginList(&destination_slots, IID_IObjectArray,
                                       reinterpret_cast<void**>(&removed_raw))))
        return;
    const ComPtr<IObjectArray> removed(removed_raw);
    if (paths.isEmpty()) {
        settings.remove(excluded_key);
        // Publish an empty list under the inferred identity.
        if (FAILED(destinations->CommitList()))
            (void)destinations->AbortList();
        return;
    }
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
