#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <winrt/Windows.UI.Xaml.Documents.h>
#include <algorithm>
#include <unordered_map>
namespace theme {
using namespace Windows::UI::ViewManagement;
using namespace Windows::UI;
using namespace Windows::UI::Xaml::Media;
using Brush = SolidColorBrush;
static Color color(unsigned c) { return {uint8_t(c >> 24), uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)}; }
struct Entry {
    const wchar_t *key;
    unsigned dark;
};
static constexpr Entry palette[] = {{L"ListViewHoverBackground", 0xff303035},
                                    {L"ListViewItemPlaceholderBackgroundThemeBrush", 0xff303035},
                                    {L"ListViewSelectedBackground", 0xff3a3a40},
                                    {L"ListViewSelectedHoverBackground", 0xff44444a},
                                    {L"ApplicationPageBackgroundThemeBrush", 0xff202023},
                                    {L"NMPageBackgroundThemeBrush", 0xff202023},
                                    {L"NMSecondaryPageBackgroundThemeBrush", 0xff29292d},
                                    {L"NMBottomButtonBarBackgroundThemeBrush", 0xff28282c},
                                    {L"PageBackgroundColor", 0xff202023},
                                    {L"NMForegroundThemeBrush", 0xffe6e6eb},
                                    {L"NMSecondaryForegroundThemeBrush", 0xffbfbfc6},
                                    {L"NMTertiaryForegroundThemeBrush", 0xffaeb0b8},
                                    {L"NMQuaternaryForegroundThemeBrush", 0xff96969e},
                                    {L"NMDividerThemeBrush", 0x14ffffff},
                                    {L"NMSecondaryDividerThemeBrush", 0x21ffffff},
                                    {L"NMHighlightBlueThemeBrush", 0xff91c4ed},
                                    {L"SelectedBackgroundColor", 0x21ffffff},
                                    {L"AppMenuFlyoutPresenterBorderBrush", 0x21ffffff},
                                    {L"AppPageTitleTextBrush", 0xffbbbbc4},
                                    {L"AppPivotHeaderDividerBrush", 0x21ffffff},
                                    {L"AppPivotHeaderForegroundSelectedBrush", 0xffff6a66},
                                    {L"AppPivotHeaderForegroundUnselectedBrush", 0xffdddddf},
                                    {L"AppPivotTitleTextBrush", 0xffc4c4cc},
                                    {L"NormalFilterContentSelectedBrush", 0xffe6e6eb},
                                    {L"FilterContentSelectedBrush", 0xffff6a66},
                                    {L"FilterDividerBrush", 0xff414146},
                                    {L"FilterContentNormalBrush", 0xffaaaaaf}};
struct Theme {
    // Store only the selected mode. The resolved system colour is never persisted.
    static constexpr wchar_t modeKey[] = L"CloudMusicAppearance";
    int mode = 0;
    weak_ref<ComboBox> selector;
    void select(int index) {
        if (index < 0 || index > 2) return;
        mode = index;
        try {
            ApplicationData::Current().LocalSettings().Values().Insert(modeKey, box_value(index));
        } catch (...) {
        }
        sync();
    }
    bool addAppearance(DependencyObject const &node, bool inside = false) {
        if (!node) return false;
        if (auto frame = node.try_as<Frame>()) {
            if (frame.Name() != L"settingFrame") return false;
            auto type = frame.CurrentSourcePageType().Name;
            std::wstring_view name(type);
            if (name.substr(0, name.find(L',')) != L"NeteaseMusic.Views.Settings.AppSettingsView") return false;
            inside = true;
        }
        if (auto panel = inside ? node.try_as<StackPanel>() : nullptr) {
            auto items = panel.Children();
            if (items.Size() >= 2) {
                auto start = items.GetAt(0).try_as<FrameworkElement>();
                if (start && start.Name() == L"AppearanceRow") return true;
                auto label = items.GetAt(0).try_as<TextBlock>();
                if (label && label.Text() == L"在线播放音质" && items.GetAt(1).try_as<ComboBox>()) {
                    StackPanel row;
                    row.Name(L"AppearanceRow");
                    row.Margin({0, 22, 3, 0});
                    TextBlock title;
                    title.Text(L"外观");
                    title.FontSize(label.FontSize());
                    title.Foreground(label.Foreground());
                    title.Margin({0, 0, 0, 6});
                    ComboBox choice;
                    choice.HorizontalAlignment(HorizontalAlignment::Stretch);
                    choice.MinHeight(30);
                    choice.BorderThickness({1, 1, 1, 1});
                    choice.BorderBrush(Brush(color(0x80919191)));
                    choice.Height(30);
                    choice.FontSize(label.FontSize());
                    choice.RequestedTheme(active ? ElementTheme::Dark : ElementTheme::Light);
                    Automation::AutomationProperties::SetName(choice, L"外观");
                    for (auto option : {L"自动（跟随系统）", L"浅色", L"深色"})
                        choice.Items().Append(box_value(hstring(option)));
                    choice.SelectedIndex(mode);
                    choice.SelectionChanged([this](IInspectable const &sender, auto &&) {
                        try {
                            select(sender.as<ComboBox>().SelectedIndex());
                        } catch (...) {
                        }
                    });
                    selector = make_weak(choice);
                    row.Children().Append(title);
                    row.Children().Append(choice);
                    items.InsertAt(0, row);
                    return true;
                }
            }
        }
        for (int i = 0, n = VisualTreeHelper::GetChildrenCount(node); i < n; ++i)
            if (addAppearance(VisualTreeHelper::GetChild(node, i), inside)) return true;
        return false;
    }
    UISettings settings;
    AccessibilitySettings accessibility;
    struct Tint {
        Brush brush;
        Color light, dark;
    };
    std::vector<Tint> tints;
    // A weak reference to a projected brush can expire while its native
    // XAML resource is still drawn. Keep the original colour until the
    // brush leaves the visible tree or the user switches back to light.
    template <class T> struct Colors {
        struct Record {
            T item;
            Color original, applied;
            bool seen;
        };
        std::unordered_map<void *, Record> changed;
        bool touch(T const &item) {
            auto it = changed.find(get_abi(item));
            if (it == changed.end()) return false;
            if (it->second.applied != item.Color()) {
                changed.erase(it);
                return false;
            }
            it->second.seen = true;
            return true;
        }
        void paint(T const &item, Color value) {
            auto old = item.Color();
            item.Color(value);
            changed.emplace(get_abi(item), Record{item, old, value, true});
        }
        void sweep(bool all = false) {
            for (auto it = changed.begin(); it != changed.end();) {
                auto &change = it->second;
                if (!all && change.seen) {
                    change.seen = false;
                    ++it;
                    continue;
                }
                try {
                    if (change.item.Color() == change.applied) change.item.Color(change.original);
                } catch (...) {
                }
                it = changed.erase(it);
            }
        }
    };
    Colors<Brush> patches;
    Colors<GradientStop> stops;
    void gradient(GradientBrush const &g) {
        for (auto const &stop : g.GradientStops()) {
            if (stops.touch(stop)) continue;
            auto c = stop.Color();
            if (c.R < 235 || c.G < 235 || c.B < 235) continue;
            auto target = color((unsigned(c.A) << 24) | 0x26262b);
            stops.paint(stop, target);
        }
    }
    // The detail-page backdrop is a blurred image with a light mask, behind
    // the cover and metadata. Dim only the overscanning background layer.
    struct Layer {
        FrameworkElement view;
        double opacity;
    };
    std::vector<Layer> backdrops;
    void dim(FrameworkElement const &fe, double opacity) {
        if (fe && fe.Opacity() == 1.0) {
            backdrops.push_back({fe, opacity});
            fe.Opacity(opacity);
        }
    }
    // Keep the vinyl, artwork, lyrics and comments untouched. The old player
    // paints a pair of white PNGs on top of the animated blurred artwork.
    void player(FrameworkElement const &blur) {
        dim(blur, 0.17);
        auto parent = VisualTreeHelper::GetParent(blur).try_as<Panel>();
        if (!parent) return;
        for (auto const &child : parent.Children()) {
            auto scroll = child.try_as<ScrollViewer>();
            if (!scroll || scroll.Name() != L"scroll") continue;
            auto root = scroll.Content().try_as<Grid>();
            if (!root || root.Name() != L"RootGrid" || root.Children().Size() < 2) continue;
            auto mask = root.Children().GetAt(0).try_as<Grid>();
            if (mask && mask.Children().Size() == 2 && mask.Children().GetAt(0).try_as<Control>() &&
                mask.Children().GetAt(1).try_as<Control>())
                dim(mask, 0.045);
        }
    }
    std::vector<Grid> headerShades;
    void clearShades(bool all) {
        std::erase_if(headerShades, [all](Grid const &shade) {
            if (!all && shade.IsLoaded()) return false;
            if (auto layer = shade.Parent().try_as<Grid>()) {
                uint32_t index;
                if (layer.Children().IndexOf(shade, index)) layer.Children().RemoveAt(index);
            }
            return true;
        });
    }
    void header(Panel const &p) {
        // Both daily and birthday headers put two XImages (stretch strip
        // and picture) in a single grid, below the date and the actions.
        auto children = p.Children();
        if (children.Size() >= 2) {
            auto art = children.GetAt(0).try_as<Grid>();
            if (art && art.Height() == 200 && art.Children().Size() == 2 &&
                art.Children().GetAt(0).try_as<Control>() && art.Children().GetAt(1).try_as<Control>()) {
                // Keep the artwork visible on the right and fade to the page
                // colour before the action bar. No overlay above text or input.
                auto shade = Markup::XamlReader::Load(LR"UI(
<Grid xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
      Grid.ColumnSpan="2" IsHitTestVisible="False">
  <Grid.Background>
    <LinearGradientBrush StartPoint="0.48,0" EndPoint="1,0">
      <GradientStop Color="#EA202023" Offset="0"/>
      <GradientStop Color="#96202023" Offset="1"/>
    </LinearGradientBrush>
  </Grid.Background>
  <Border>
    <Border.Background>
      <LinearGradientBrush StartPoint="0,0" EndPoint="0,1">
        <GradientStop Color="#00202023" Offset="0.32"/>
        <GradientStop Color="#FF202023" Offset="0.97"/>
      </LinearGradientBrush>
    </Border.Background>
  </Border>
</Grid>)UI").as<Grid>();
                art.Children().Append(shade);
                headerShades.push_back(shade);
            }
        }
        for (auto const &child : p.Children()) {
            auto fe = child.try_as<FrameworkElement>();
            if (fe && p.ActualWidth() > 0 && fe.ActualWidth() > p.ActualWidth() + 8 && fe.ActualHeight() > 90 &&
                fe.Opacity() == 1.0) {
                dim(fe, 0.14);
            }
        }
    }
    // Some detail pages have no HeaderContainer. Match packaged backgrounds
    // by their URI, never by the brightness of album art or user photos.
    void artwork(FrameworkElement const &element, ImageSource const &source) {
        auto bitmap = source.try_as<Imaging::BitmapImage>();
        if (!bitmap) return;
        auto uri = bitmap.UriSource();
        if (!uri || uri.SchemeName() != L"ms-appx") return;
        auto path = uri.Path();
        std::wstring_view s(path);
        if (s.starts_with(L"/Assets/Images/artist-detail-bg-cover.")) {
            dim(element, 0.08);
        } else if (s.starts_with(L"/Assets/Images/myprivatecloud_bg.")) {
            dim(element, 0.55);
        }
    }
    enum Role { Surface, Ink, Line };
    void tint(Media::Brush const &brush, Role role) {
        if (!brush) return;
        if (auto g = brush.try_as<GradientBrush>()) {
            gradient(g);
            return;
        }
        auto b = brush.try_as<Brush>();
        if (!b || patches.touch(b)) return;
        auto c = b.Color();
        if (!c.A) return;
        unsigned rgb = (c.R << 16) | (c.G << 8) | c.B;
        unsigned replacement = 0;
        if (role == Surface) {
            if (rgb == 0xf2f2f3)
                replacement = 0x303035;
            else if (rgb == 0xe8e8ea)
                replacement = 0x3a3a40;
            else if (rgb == 0xdedee0)
                replacement = 0x44444a;
            else if (rgb == 0xffffff && (c.A == 0x80 || c.A == 0x4d || c.A == 0x7b))
                replacement = 0x53535a;
            else if (rgb == 0xffffff && c.A == 0x66)
                replacement = 0x56565d;
            else if (rgb == 0xf3f3f5)
                replacement = 0x19191d;
            else if (rgb == 0xffffff && c.A >= 0xb4)
                replacement = 0x29292e;
            else if (rgb == 0xd6d8da || rgb == 0xd2d3d6 || rgb == 0xe3e3e5)
                replacement = 0x38383e;
            else if (rgb == 0xe8e8ed || rgb == 0xe8e9ea || rgb == 0xe9ebf0 || rgb == 0xedeef2 ||
                     rgb == 0xf2f2f2 || rgb == 0xeaeaea || rgb == 0xf9f9f9 || rgb == 0xf5f5f7)
                replacement = 0x2c2c31;
            else if (rgb == 0xfcf6cc)
                replacement = 0x423921;
            else if (rgb == 0xfff1f1 || rgb == 0xffede6)
                replacement = 0x482b30;
            else if (rgb == 0xd9eafd || rgb == 0xf3faff)
                replacement = 0x24374b;
            else if (rgb == 0xe9ffec)
                replacement = 0x253c30;
            else if (rgb == 0xfafafc)
                replacement = 0x202023;
            else if (rgb == 0xf7f7f7)
                replacement = 0x27272c;
            else if ((rgb == 0 || rgb == 0x1f2133) && c.A <= 80)
                replacement = 0xffffff;
        } else {
            if (rgb == 0xb12525)
                replacement = role == Line ? 0xc76060 : 0xff9290;
            else if (rgb == 0xbc2f2d || rgb == 0xc62e2e || rgb == 0xc42c2e || rgb == 0xc62f2f ||
                     rgb == 0xc72e2e || rgb == 0xbc2f2e)
                replacement = 0xff807c;
            else if (rgb == 0x242633)
                replacement = 0xd8d8dd;
            else if (rgb == 0x333333 || !rgb)
                replacement = 0xe5e5ea;
            else if (rgb == 0x666666 || rgb == 0x1f2133)
                replacement = 0xbdbdc6;
            else if (rgb == 0x999999 || rgb == 0x979797)
                replacement = 0xaaaaaf;
            else if (role == Line && (rgb == 0xe1e1e2 || rgb == 0xdddddd))
                replacement = 0x44444a;
        }
        if (!replacement) return;
        auto target = color((unsigned(c.A) << 24) | replacement);
        if (role == Ink && !rgb && (c.A == 0x4d || c.A == 0x66)) target.A = 0xb0;
        try {
            patches.paint(b, target);
        } catch (...) {
        }
    }
    // SideBarGroupListControl uses a local brush for its pointer states.
    // Recolour it before hover, since a visual state need not trigger layout.
    void sidebarHover(DependencyObject node) {
        static thread_local auto key = box_value(hstring(L"SideBarListViewSelectedHoverBackground"));
        for (; node; node = VisualTreeHelper::GetParent(node)) {
            auto owner = node.try_as<FrameworkElement>();
            if (!owner || !owner.Resources().HasKey(key)) continue;
            auto brush = owner.Resources().Lookup(key).try_as<Brush>();
            if (brush && !patches.touch(brush) && brush.Color() == color(0xffe8e8eb))
                patches.paint(brush, color(0xff2c2c31));
            break;
        }
    }
    // The concert crowd is baked into a nearly white image. Use its red
    // channel contrast as a mask, fading the warm tint towards the footer.
    static fire_and_forget concert(weak_ref<Grid> owner, Brush fallback) {
        try {
            auto file = co_await StorageFile::GetFileFromApplicationUriAsync(
                Uri(L"ms-appx:///Assets/Images/login_bg.scale-200.png"));
            auto stream = co_await file.OpenReadAsync();
            Imaging::WriteableBitmap art(1, 1);
            co_await art.SetSourceAsync(stream);
            int w = art.PixelWidth(), h = art.PixelHeight();
            auto buffer = art.PixelBuffer();
            auto pixel = buffer.data();
            for (int y = 0; y < h; ++y) {
                int warmth = std::max(0, 24 - 42 * y / h);
                for (int x = 0; x < w; ++x, pixel += 4) {
                    int crowd = std::clamp(int(pixel[2]) - pixel[1], 0, 44);
                    pixel[0] = uint8_t(38 + crowd / 4);
                    pixel[1] = uint8_t(34 + crowd / 4);
                    pixel[2] = uint8_t(34 + warmth + crowd);
                    pixel[3] = 255;
                }
            }
            art.Invalidate();
            auto grid = owner.get();
            if (!grid || grid.Background() != fallback) co_return;
            ImageBrush image;
            image.Stretch(Stretch::Fill);
            image.ImageSource(art);
            grid.Background(image);
        } catch (...) {
            // The solid dark fallback also works when the asset is missing.
        }
    }
    struct LoginSurface {
        weak_ref<Grid> root;
        Media::Brush background{nullptr};
        struct Action {
            weak_ref<Control> button;
            Media::Brush fill, edge, text;
        };
        std::vector<Action> actions;
        void restore() {
            if (auto grid = root.get()) grid.Background(background);
            for (auto const &a : actions)
                if (auto button = a.button.get()) {
                    button.Background(a.fill);
                    button.BorderBrush(a.edge);
                    button.Foreground(a.text);
                }
            *this = {};
        }
        void show(Frame const &frame) {
            auto page = frame.Content().try_as<Page>();
            auto grid = page ? page.Content().try_as<Grid>() : nullptr;
            if (!grid || root.get() == grid || !grid.Background().try_as<ImageBrush>()) return;
            auto type = frame.CurrentSourcePageType().Name;
            if (!std::wstring_view(type).starts_with(L"NeteaseMusic.Views.Login.PhoneEntranceView")) return;
            restore();
            root = make_weak(grid);
            background = grid.Background();
            Brush fallback(color(0xff222226));
            grid.Background(fallback);
            concert(root, fallback);
            for (auto const &child : grid.Children()) {
                auto button = child.try_as<Control>();
                if (!button) continue;
                auto edge = button.BorderBrush().try_as<Brush>();
                if (!edge || edge.Color() != color(0xffd33a31)) continue;
                bool primary = actions.empty();
                actions.push_back({make_weak(button), button.Background(), edge, button.Foreground()});
                button.Background(Brush(color(primary ? 0xffce3535 : 0x40222226)));
                button.BorderBrush(Brush(color(primary ? 0xffce3535 : 0x66ff9490)));
                button.Foreground(Brush(color(primary ? 0xffffffff : 0xffff9a96)));
            }
        }
    } login;
    weak_ref<Frame> loginFrame;
    using Clock = std::chrono::steady_clock;
    Clock::time_point scrollingUntil{};
    // Listen once per live control. Recycling a list row does not require
    // retinting every sibling, the sidebar, and all cached pages.
    template <typename T> struct Subscription {
        T view;
        event_token token;
    };
    std::unordered_map<void *, Subscription<ScrollViewer>> scrolls;
    std::unordered_map<void *, Subscription<ListViewBase>> lists;
    std::vector<Primitives::SelectorItem> pendingRows;
    void watch(ScrollViewer const &scroll) {
        auto key = get_abi(scroll);
        if (scrolls.contains(key)) return;
        auto token = scroll.ViewChanged([this](auto &&, auto &&) {
            scrollingUntil = Clock::now() + 180ms;
        });
        scrolls.emplace(key, Subscription<ScrollViewer>{scroll, token});
    }
    void watch(ListViewBase const &list) {
        auto key = get_abi(list);
        if (lists.contains(key)) return;
        auto token = list.ContainerContentChanging([this](auto &&, ContainerContentChangingEventArgs const &args) {
            if (args.InRecycleQueue() || args.Phase() != 0) return;
            if (auto row = args.ItemContainer()) pendingRows.push_back(row);
        });
        lists.emplace(key, Subscription<ListViewBase>{list, token});
    }
    void unwatch(bool all) {
        std::erase_if(scrolls, [all](auto const &entry) {
            auto const &s = entry.second;
            if (!all && s.view.IsLoaded()) return false;
            s.view.ViewChanged(s.token);
            return true;
        });
        std::erase_if(lists, [all](auto const &entry) {
            auto const &s = entry.second;
            if (!all && s.view.IsLoaded()) return false;
            s.view.ContainerContentChanging(s.token);
            return true;
        });
        pendingRows.clear();
    }
    void visit(DependencyObject const &node) {
        if (!node) return;
        if (auto view = node.try_as<FrameworkElement>()) {
            if (view.Visibility() == Visibility::Collapsed) return;
            auto name = view.Name();
            if (name == L"loginFrame") {
                if (auto frame = view.try_as<Frame>()) {
                    loginFrame = make_weak(frame);
                    if (frame.RequestedTheme() != ElementTheme::Dark) frame.RequestedTheme(ElementTheme::Dark);
                    login.show(frame);
                }
            }
            if (name == L"MusicQrPage") {
                if (auto link = view.FindName(L"Refresh").try_as<Control>()) {
                    auto b = link.Foreground().try_as<Brush>();
                    if (b && !patches.touch(b) && b.Color() == color(0xffc62f2f))
                        patches.paint(b, color(0xffff8985));
                }
                return;
            }
            if (name == L"switchBlurBackground") player(view);
            if (name == L"SidebarListview") sidebarHover(node);
            // XImage draws its pale fallback PNG beneath the real cover (OverrideGrid).
            if (name == L"DefaultGrid") dim(view, 0.14);
        }
        if (auto p = node.try_as<Panel>()) {
            if (p.Name() == L"HeaderContainer") header(p);
            if (auto image = p.Background().try_as<ImageBrush>(); image && !p.Children().Size())
                artwork(p, image.ImageSource());
            if (p.Name() == L"selectedGrid" && p.ActualWidth() <= 3) {
                if (auto b = p.Background().try_as<Brush>();
                    b && b.Color() == settings.GetColorValue(UIColorType::Accent))
                    p.Background(Brush(color(0xffbc2f2d)));
            }
            // Only page roots use black as a fallback canvas. Leave black
            // artwork, the vinyl and video surfaces alone.
            if (auto bg = p.Background().try_as<Brush>();
                bg && bg.Color() == color(0xff000000) && VisualTreeHelper::GetParent(p).try_as<Page>()) {
                try {
                    patches.paint(bg, color(0xff202023));
                } catch (...) {
                }
            }
            tint(p.Background(), Surface);
        } else if (auto b = node.try_as<Border>()) {
            tint(b.Background(), Surface);
            tint(b.BorderBrush(), Line);
        } else if (auto c = node.try_as<Control>()) {
            if (auto scroll = c.try_as<ScrollViewer>()) watch(scroll);
            if (auto list = c.try_as<ListViewBase>()) watch(list);
            tint(c.Background(), Surface);
            tint(c.Foreground(), Ink);
        } else if (auto image = node.try_as<Image>())
            artwork(image, image.Source());
        else if (auto text = node.try_as<TextBlock>()) {
            tint(text.Foreground(), Ink);
            // Detail labels can specify their own foreground on each Run.
            // Leave plain data-bound song titles on the fast text path.
            if (!text.GetBindingExpression(TextBlock::TextProperty())) {
                auto runs = text.Inlines();
                if (runs.Size() > 1)
                    for (auto const &run : runs) tint(run.Foreground(), Ink);
            }
        } else if (auto rich = node.try_as<RichTextBlock>()) {
            tint(rich.Foreground(), Ink);
            for (auto const &block : rich.Blocks())
                if (auto para = block.try_as<Documents::Paragraph>()) {
                    tint(para.Foreground(), Ink);
                    for (auto const &span : para.Inlines())
                        tint(span.Foreground(), Ink);
                }
        } else if (auto shape = node.try_as<Shapes::Shape>()) {
            tint(shape.Fill(), shape.ActualWidth() > 90 && shape.ActualHeight() > 30 ? Surface : Ink);
            tint(shape.Stroke(), Line);
        } else if (auto icon = node.try_as<IconElement>())
            tint(icon.Foreground(), Ink);
        for (int i = 0, n = VisualTreeHelper::GetChildrenCount(node); i < n; ++i)
            visit(VisualTreeHelper::GetChild(node, i));
    }
    bool active = false;
    DispatcherTimer timer;
    Clock::time_point nextRefresh{};
    void refresh() {
        try {
            auto w = Window::Current();
            auto popups = VisualTreeHelper::GetOpenPopups(w);
            auto current = selector.get();
            if (!current || !current.IsLoaded())
                for (auto const &pop : popups)
                    if (addAppearance(pop.Child())) break;
            if (!active) return;
            unwatch(false);
            clearShades(false);
            if (auto grid = login.root.get(); login.background && (!grid || !grid.IsLoaded())) login.restore();
            std::erase_if(backdrops, [](auto const &layer) {
                if (layer.view.IsLoaded()) return false;
                if (std::abs(layer.view.Opacity() - layer.opacity) < 0.0001) layer.view.Opacity(1);
                return true;
            });
            visit(w.Content());
            for (auto const &pop : popups)
                visit(pop.Child());
            patches.sweep();
            stops.sweep();
        } catch (...) {
        }
    }
    void apply(bool dark) {
        active = dark;
        scrollingUntil = {};
        if (!dark) {
            unwatch(true);
            clearShades(true);
            login.restore();
            if (auto frame = loginFrame.get()) frame.RequestedTheme(ElementTheme::Default);
            patches.sweep(true);
            for (auto const &layer : backdrops)
                if (std::abs(layer.view.Opacity() - layer.opacity) < 0.0001) layer.view.Opacity(1);
            backdrops.clear();
            stops.sweep(true);
        }
        auto root = Window::Current().Content().as<FrameworkElement>();
        root.RequestedTheme(dark ? ElementTheme::Dark : ElementTheme::Light);
        if (auto choice = selector.get()) choice.RequestedTheme(dark ? ElementTheme::Dark : ElementTheme::Light);
        for (auto const &t : tints)
            t.brush.Color(dark ? t.dark : t.light);
        refresh();
    }
    void sync() {
        auto c = settings.GetColorValue(UIColorType::Background);
        bool dark =
            !accessibility.HighContrast() && (mode == 2 || (mode == 0 && c.R * 2 + c.G * 5 + c.B < 8 * 128));
        if (dark != active) apply(dark);
    }
    void start() {
        auto values = ApplicationData::Current().LocalSettings().Values();
        if (values.HasKey(modeKey)) mode = unbox_value_or<int>(values.Lookup(modeKey), 0);
        if (mode < 0 || mode > 2) mode = 0;
        timer.Tick([this](auto &&, auto &&) {
            timer.Stop();
            auto now = Clock::now();
            if (active && now < scrollingUntil) {
                timer.Interval(std::chrono::ceil<TimeSpan>(scrollingUntil - now));
                timer.Start();
                return;
            }
            nextRefresh = now + 145ms;
            refresh();
        });
        Window::Current().Content().as<FrameworkElement>().LayoutUpdated([this](auto &&, auto &&) {
            auto now = Clock::now();
            if (active && !pendingRows.empty()) {
                // Item templates are populated after ContainerContentChanging.
                std::vector<Primitives::SelectorItem> rows;
                rows.swap(pendingRows);
                for (auto const &row : rows) {
                    try {
                        if (row.IsLoaded()) visit(row);
                    } catch (...) {
                    }
                }
            }
            if (timer.IsEnabled()) return;
            if (active && now < scrollingUntil) {
                timer.Interval(std::chrono::ceil<TimeSpan>(scrollingUntil - now));
                timer.Start();
                return;
            }
            if (active && now >= nextRefresh) {
                nextRefresh = now + 145ms;
                refresh();
                return;
            }
            timer.Interval(active ? std::chrono::ceil<TimeSpan>(nextRefresh - now) : 145ms);
            timer.Start();
        });
        auto resources = Application::Current().Resources();
        for (auto entry : palette)
            try {
                auto b = resources.Lookup(box_value(hstring(entry.key))).try_as<Brush>();
                if (b) tints.push_back({b, b.Color(), color(entry.dark)});
            } catch (...) {
            }
        auto notify = [this, d = Window::Current().Dispatcher()](auto &&, auto &&) {
            try {
                d.RunAsync(CoreDispatcherPriority::Normal, [this] {
                    try {
                        sync();
                    } catch (...) {
                    }
                });
            } catch (...) {
            }
        };
        settings.ColorValuesChanged(notify);
        accessibility.HighContrastChanged(notify);
        Window::Current().Activated([this](auto &&, auto &&) {
            try {
                sync();
            } catch (...) {
            }
        });
        sync();
    }
};
static Theme &current() {
    static thread_local Theme t;
    return t;
}
static void install() { current().start(); }
} // namespace theme
