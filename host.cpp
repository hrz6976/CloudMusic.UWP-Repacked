#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Navigation.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Web.Http.h>
#include <winrt/Windows.Web.Http.Headers.h>
#include <winrt/Windows.Web.Http.Filters.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.System.h>
#include <chrono>
#include <thread>
#include <string>
using namespace winrt;
using namespace Windows::Foundation;
using namespace Windows::UI::Xaml;
using namespace Windows::UI::Xaml::Controls;
using namespace Windows::Storage;
using namespace Windows::ApplicationModel::Core;
using namespace std::chrono_literals;
using Windows::UI::Core::CoreDispatcherPriority;
extern "C" __declspec(dllimport) int RHBinder__ShimExeMain();

#include "qr/login.hpp"
#include "theme.hpp"
using V = Media::VisualTreeHelper;
static Frame findLoginFrame(DependencyObject const &parent, int depth = 0) {
    if (!parent || depth > 24) return nullptr;
    if (auto frame = parent.try_as<Frame>(); frame && frame.Name() == L"loginFrame") return frame;
    if (auto root = parent.try_as<FrameworkElement>()) {
        if (auto named = root.FindName(L"loginFrame"))
            if (auto f = named.try_as<Frame>()) return f;
    }
    for (int i = 0, n = V::GetChildrenCount(parent); i < n; ++i)
        if (auto f = findLoginFrame(V::GetChild(parent, i), depth + 1)) return f;
    return nullptr;
}

// .NET Native normally appends the assembly identity to TypeName.Name.
static constexpr bool isPhoneLogin(std::wstring_view name) {
    return name.substr(0, name.find(L',')) == L"NeteaseMusic.Views.Login.PhoneLoginView";
}

static_assert(isPhoneLogin(L"NeteaseMusic.Views.Login.PhoneLoginView"));
static_assert(isPhoneLogin(L"NeteaseMusic.Views.Login.PhoneLoginView, NeteaseMusic, Version=1.0.0.0, "
                           L"Culture=neutral, PublicKeyToken=null"));
static_assert(!isPhoneLogin(L"NeteaseMusic.Views.Login.PhoneLoginViewModel"));
static_assert(!isPhoneLogin(L"NeteaseMusic.Views.Login.PhoneEntranceView, NeteaseMusic"));

static void replaceForm(Frame const &frame) {
    if (!frame || !isPhoneLogin(frame.CurrentSourcePageType().Name)) return;
    auto page = frame.Content().try_as<Page>();
    if (!page || !page.Content()) return;
    auto body = page.Content().try_as<FrameworkElement>();
    if (body && body.Name() != L"MusicQrPage") page.Content(qr::makePanel());
}

static void observeLogin() {
    static thread_local weak_ref<Frame> current;
    static thread_local weak_ref<DependencyObject> knownPopup;
    static thread_local bool inLayout = false;
    if (inLayout) return;
    inLayout = true;
    try {
        auto window = Window::Current();
        if (window)
            for (auto const &popup : V::GetOpenPopups(window)) {
                auto root = popup.Child();
                if (!root) continue;
                if (knownPopup.get() == root) {
                    if (auto frame = current.get()) {
                        replaceForm(frame);
                        break;
                    }
                }
                if (auto frame = findLoginFrame(root)) {
                    current = make_weak(frame);
                    knownPopup = make_weak(root.as<DependencyObject>());
                    frame.Navigated([](IInspectable const &sender, auto const &) {
                        try {
                            replaceForm(sender.as<Frame>());
                        } catch (...) {
                        }
                    });
                    frame.Loaded([](IInspectable const &sender, auto const &) {
                        try {
                            replaceForm(sender.as<Frame>());
                        } catch (...) {
                        }
                    });
                    replaceForm(frame);
                    break;
                }
            }
    } catch (...) {
    }
    inLayout = false;
}
static bool install_ui() {
    auto root = Window::Current().Content().try_as<FrameworkElement>();
    if (!root) return false;
    try { theme::install(); } catch (...) {}
    root.LayoutUpdated([](auto &&, auto &&) { observeLogin(); });
    observeLogin();
    return true;
}
static void attach() noexcept {
    for (int i = 0; i < 45; ++i) {
        std::this_thread::sleep_for(500ms);
        try {
            auto view = CoreApplication::MainView();
            if (!view) continue;
            auto dispatcher = view.Dispatcher();
            if (!dispatcher) continue;
            auto done = std::make_shared<std::atomic<bool>>(false);
            dispatcher
                .RunAsync(CoreDispatcherPriority::Normal,
                          [done] {
                              try {
                                  if (Window::Current() && Window::Current().Content()) *done = install_ui();
                              } catch (...) {
                              }
                          })
                .get();
            if (*done) return;
        } catch (...) {
        }
    }
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    try {
        std::thread([] {
            try {
                init_apartment(apartment_type::multi_threaded);
                attach();
                uninit_apartment();
            } catch (...) {
            }
        }).detach();
    } catch (...) {
    }
    return RHBinder__ShimExeMain();
}
