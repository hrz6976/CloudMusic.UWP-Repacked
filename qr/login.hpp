#pragma once
#include "qrcodegen.hpp"
#include "session.hpp"
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <atomic>
#include <memory>

namespace qr {
using namespace Windows::Web::Http;
using namespace Windows::Web::Http::Filters;
using namespace Windows::Data::Json;
using namespace Windows::Storage;
using namespace Windows::UI;
using namespace Windows::UI::Xaml::Media::Imaging;
using namespace Windows::UI::Xaml::Media;
using namespace Windows::UI::Xaml::Controls;
using namespace std::chrono_literals;
using namespace session;

inline ApplicationDataContainer group(ApplicationDataContainer const &root, hstring const &name) {
    return root.CreateContainer(name, ApplicationDataCreateDisposition::Always);
}
inline ApplicationDataContainer settings() {
    return group(ApplicationData::Current().LocalSettings(), L"usersettings");
}
inline bool signed_in() {
    auto user = settings();
    auto acct = group(user, L"account").Values();
    if (!acct.HasKey(L"id") || !acct.HasKey(L"anonimousUser") ||
        unbox_value_or<bool>(acct.Lookup(L"anonimousUser"), true))
        return false;
    return user.Values().HasKey(L"cookies") &&
           std::wstring_view(unbox_value<hstring>(user.Values().Lookup(L"cookies"))).find(L"MUSIC_U=") !=
               std::wstring_view::npos;
}
inline bool commit(JsonObject const &info, Jar const &jar) {
    if (!jar.contains(L"MUSIC_U") || info.GetNamedNumber(L"code", 0) != 200 || signed_in()) return false;
    auto acct = info.GetNamedObject(L"account");
    auto profile = info.GetNamedObject(L"profile");
    auto uid = static_cast<int64_t>(acct.GetNamedNumber(L"id", 0));
    if (uid <= 0 || profile.GetNamedNumber(L"userId", 0) != static_cast<double>(uid) ||
        acct.GetNamedNumber(L"status", 0) != 0)
        return false;
    auto user = settings();
    auto account = group(user, L"account").Values();
    auto details = group(user, L"profile").Values();
    auto cookies = hstring(encode(jar));
    auto values = user.Values();
    // Keep the account consistent if any setting fails to persist.
    struct Change {
        Windows::Foundation::Collections::IPropertySet bag;
        hstring key;
        IInspectable prior;
    };
    std::vector<Change> changes;
    auto set = [&](auto bag, hstring name, auto value) {
        changes.push_back({bag, name, bag.HasKey(name) ? bag.Lookup(name) : nullptr});
        bag.Insert(name, box_value(value));
    };
    try {
        set(details, L"userid", uid);
        for (auto k : {L"nickname", L"avatarUrl", L"backgroundUrl"}) {
            auto value = profile.GetNamedString(k, L"");
            if (value.size() < 1024) set(details, k, value);
        }
        if (profile.HasKey(L"vipType"))
            set(details, L"vipType", static_cast<int32_t>(profile.GetNamedNumber(L"vipType", 0)));
        set(account, L"type", static_cast<int32_t>(acct.GetNamedNumber(L"type", 1)));
        set(account, L"status", static_cast<int32_t>(acct.GetNamedNumber(L"status", 0)));
        set(account, L"id", uid);
        set(values, L"cookies", cookies);
        set(account, L"anonimousUser", false);
        if (signed_in() && unbox_value<hstring>(values.Lookup(L"cookies")) == cookies) return true;
    } catch (...) {
    }
    for (auto i = changes.rbegin(); i != changes.rend(); ++i)
        try {
            if (i->prior)
                i->bag.Insert(i->key, i->prior);
            else if (i->bag.HasKey(i->key))
                i->bag.Remove(i->key);
        } catch (...) {
        }
    return false;
}

inline WriteableBitmap draw(hstring const &key) {
    auto address = to_string(L"https://music.163.com/login?codekey=" + Uri::EscapeComponent(key));
    using qrcodegen::QrCode;
    auto qr = QrCode::encodeText(address.c_str(), QrCode::Ecc::MEDIUM);
    int span = qr.getSize() + 8;
    int scale = std::max(1, 240 / span);
    int side = span * scale;
    WriteableBitmap bmp(side, side);
    auto buf = bmp.PixelBuffer();
    auto pixels = reinterpret_cast<uint32_t *>(buf.data());
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++)
            pixels[y * side + x] = qr.getModule(x / scale - 4, y / scale - 4) ? 0xff121212 : 0xffffffff;
    bmp.Invalidate();
    return bmp;
}

template <class T> auto wait(T const &op) {
    if (op.wait_for(12s) == AsyncStatus::Started) {
        op.Cancel();
        throw std::runtime_error("timeout");
    }
    return op.GetResults();
}

struct Client {
    HttpClient http{nullptr};
    Jar jar;
    Client() {
        HttpBaseProtocolFilter filter;
        filter.AllowAutoRedirect(false);
        filter.CookieUsageBehavior(HttpCookieUsageBehavior::NoCookies);
        filter.AllowUI(false);
        http = HttpClient(filter);
        http.DefaultRequestHeaders().Referer(Uri(L"https://music.163.com/"));
    }
    JsonObject post(hstring const &route, hstring const &key = L"") {
        auto form = single_threaded_map<hstring, hstring>();
        if (route != L"nuser/account/get") form.Insert(L"type", L"3");
        if (!key.empty()) form.Insert(L"key", key);
        HttpRequestMessage req(HttpMethod::Post(), Uri(L"https://music.163.com/api/" + route));
        req.Content(HttpFormUrlEncodedContent(form));
        if (!jar.empty()) {
            auto raw = encode(jar);
            raw.pop_back();
            if (!req.Headers().TryAppendWithoutValidation(L"Cookie", hstring(raw)))
                throw std::runtime_error("headers");
        }
        auto response = wait(http.SendRequestAsync(req));
        response.EnsureSuccessStatusCode();
        auto headers = response.Headers();
        if (headers.HasKey(L"Set-Cookie")) merge(jar, headers.Lookup(L"Set-Cookie"));
        return JsonObject::Parse(wait(response.Content().ReadAsStringAsync()));
    }
};
struct Login {
    Image picture;
    TextBlock message;
    std::atomic<int> generation{0};
    bool committed = false;
};
inline fire_and_forget poll(std::shared_ptr<Login> state, int id) {
    apartment_context ui;
    bool failed = false;
    try {
        state->picture.Source(nullptr);
        state->message.Text(L"正在获取二维码…");
        co_await resume_background();
        Client client;
        for (int round = 0; round < 3 && state->generation == id; round++) {
            auto start = client.post(L"login/qrcode/unikey");
            auto key = start.GetNamedString(L"unikey", L"");
            if (key.empty() || key.size() > 512 || start.GetNamedNumber(L"code", 0) != 200)
                throw std::runtime_error("no key");
            co_await ui;
            if (state->generation != id) co_return;
            auto bmp = draw(key);
            state->picture.Source(bmp);
            state->message.Text(L"请使用网易云音乐 App 扫一扫");
            co_await resume_background();
            for (int attempt = 0; attempt < 90; attempt++) {
                co_await resume_after(2s);
                if (state->generation != id) co_return;
                auto result = client.post(L"login/qrcode/client/login", key);
                auto code = int(result.GetNamedNumber(L"code", 0));
                if (state->generation != id) co_return;
                if (code == 800) break;
                if (code == 801) continue;
                if ((code == 803 || code == 200) && client.jar.contains(L"MUSIC_U")) {
                    auto cookie = client.jar.at(L"MUSIC_U");
                    auto info = client.post(L"nuser/account/get");
                    if (!client.jar.contains(L"MUSIC_U") || cookie != client.jar.at(L"MUSIC_U"))
                        throw std::runtime_error("session changed");
                    co_await ui;
                    if (state->generation != id) co_return;
                    if (!commit(info, client.jar)) throw std::runtime_error("save failed");
                    state->committed = true;
                    state->picture.Source(nullptr);
                    state->message.Text(L"登录成功，正在重新打开播放器…");
                    try {
                        co_await CoreApplication::RequestRestartAsync(L"");
                    } catch (...) {
                    }
                    state->message.Text(L"已保存登录，请完全退出并重新打开修复版");
                    co_return;
                }
                co_await ui;
                if (state->generation != id) co_return;
                if (code != 802) {
                    state->picture.Source(nullptr);
                    state->message.Text(L"网易云返回 " + to_hstring(code) + L"，请刷新或使用微信登录");
                    co_return;
                }
                state->message.Text(L"已扫码，请在手机上确认登录");
                co_await resume_background();
            }
        }
        failed = true;
    } catch (...) {
        failed = true;
    }
    if (failed) try {
            co_await ui;
            if (state->generation == id) {
                state->picture.Source(nullptr);
                state->message.Text(state->committed ? L"请重新打开修复版"
                                                     : L"扫码未完成，请刷新重试或使用微信登录");
            }
        } catch (...) {
        }
}

// The original LoginContainer owns navigation, back/close and the other
// providers. Only swap the form inside its PhoneLoginView.
inline FrameworkElement makePanel() {
    auto view = Markup::XamlReader::Load(LR"XAML(
<Viewbox xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
         xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
         x:Name="MusicQrPage" Stretch="Uniform" StretchDirection="DownOnly"
         Margin="12,30,12,10" HorizontalAlignment="Center" VerticalAlignment="Center">
    <StackPanel Width="280" HorizontalAlignment="Center">
        <TextBlock Text="扫码登录" TextAlignment="Center" FontSize="21" FontWeight="SemiBold" Margin="0,0,0,16"/>
        <Border Width="226" Height="226" Background="White" BorderBrush="#22000000"
                BorderThickness="1" HorizontalAlignment="Center">
            <Image x:Name="QrImage" Stretch="Uniform" AutomationProperties.Name="网易云音乐登录二维码"/>
        </Border>
        <TextBlock x:Name="Hint" FontSize="14" TextAlignment="Center" TextWrapping="Wrap"
                   Margin="0,12,0,2" Text="正在获取二维码…"/>
        <HyperlinkButton x:Name="Refresh" Content="刷新二维码" HorizontalAlignment="Center"
                         FontSize="13" Foreground="#C62F2F" Padding="12,7"/>
    </StackPanel>
</Viewbox>)XAML")
                    .as<FrameworkElement>();
    auto state = std::make_shared<Login>();
    state->picture = view.FindName(L"QrImage").as<Image>();
    state->message = view.FindName(L"Hint").as<TextBlock>();
    auto refresh = view.FindName(L"Refresh").as<HyperlinkButton>();
    refresh.Click([state](auto &&, auto &&) {
        if (!state->committed) poll(state, ++state->generation);
    });
    view.Loaded([state](auto &&, auto &&) {
        if (!state->committed) poll(state, ++state->generation);
    });
    view.Unloaded([state](auto &&, auto &&) { ++state->generation; });
    return view;
}
} // namespace qr
