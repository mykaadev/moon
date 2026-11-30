#include "UI/UIContext.h"

#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "UI/UI.h"
#include "UIImGui.h"

#include <imgui_internal.h>
#include <toml.hpp>

#include <cfloat>
#include <cstdio>
#include <optional>
#include <sstream>
#include <string>

static constexpr FLogCategory LogUI{"UI"};

// The id of the dock space that holds the panels
static constexpr const char* DockSpaceName = "MoonDockSpace";

// The fonts are compiled into the program, so every application has them without files
static constexpr unsigned char InterRegularData[] = {
#embed "../Resources/Fonts/Inter-Regular.ttf"
};

static constexpr unsigned char InterSemiBoldData[] = {
#embed "../Resources/Fonts/Inter-SemiBold.ttf"
};

static constexpr unsigned char MonoData[] = {
#embed "../Resources/Fonts/JetBrainsMono-Regular.ttf"
};

static constexpr unsigned char IconData[] = {
#embed "../Resources/Fonts/LucideIcons.ttf"
};

// Loads the embedded fonts into the ImGui font atlas
class FUIFontLoader final
{
public: // Functions
    FUIFontLoader() = delete;

    /** Adds a text font with the icon font merged in. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddTextFont(const unsigned char* Data, int32 Size, const char* Name)
    {
        ImFont* const Font = AddFont(Data, Size, Name, ReferenceSize, false);
        if (Font == nullptr)
        {
            return nullptr;
        }

        // Icons are as tall as the text's capitals and descenders together, centered on the line
        ImFontConfig IconConfig;
        IconConfig.MergeMode = true;
        IconConfig.FontDataOwnedByAtlas = false;
        IconConfig.GlyphOffset = ImVec2(0.0f, IconOffsetPerLine * ReferenceSize);
        IconConfig.GlyphMinAdvanceX = IconSizePerLine * ReferenceSize;
        CopyName("Icons", IconConfig);
        // The atlas only reads the data; it needs a mutable pointer because it can also own data
        if (ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(IconData), static_cast<int>(sizeof(IconData)), IconSizePerLine * ReferenceSize, &IconConfig) == nullptr)
        {
            return nullptr;
        }
        return Font;
    }

    /** Adds a font without icons. Null when the atlas refuses the data */
    [[nodiscard]] static ImFont* AddFont(const unsigned char* Data, int32 Size, const char* Name, float SizePixels, bool bMerge)
    {
        ImFontConfig Config;
        Config.MergeMode = bMerge;
        Config.FontDataOwnedByAtlas = false;
        CopyName(Name, Config);
        return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(Data), static_cast<int>(Size), SizePixels, &Config);
    }

    /** Line height of a text font for an em size, in the same units */
    [[nodiscard]] static float TextLineHeight(float EmSize) { return EmSize * InterLinePerEm; }

    /** Line height of the monospace font for an em size, in the same units */
    [[nodiscard]] static float MonoLineHeight(float EmSize) { return EmSize * MonoLinePerEm; }

private:
    /** Writes Name into the debug name of Config */
    static void CopyName(const char* Name, ImFontConfig& Config)
    {
        std::snprintf(Config.Name, sizeof(Config.Name), "%s", Name);
    }

private: // Variables
    /** The size that offsets of merged fonts are relative to, in pixels. Any size works; fonts are drawn at the size each widget asks for */
    static constexpr float ReferenceSize = 16.0f;

    /** Line height of Inter for each em: (ascent - descent) / units per em = 2478 / 2048 */
    static constexpr float InterLinePerEm = 1.21f;

    /** Line height of JetBrains Mono for each em: (ascent - descent) / units per em = 1320 / 1000 */
    static constexpr float MonoLinePerEm = 1.32f;

    /** Size of an icon for each pixel of text line height: 14 px icons next to 12 px text */
    static constexpr float IconSizePerLine = 0.96f;

    /** Downward shift of icons for each pixel of text line height, so that they sit centered on the text */
    static constexpr float IconOffsetPerLine = 0.12f;

    // The UI context loads the fonts at the reference size
    friend class MUIContext;
};

TResult<TUniquePtr<MUIContext>> MUIContext::Create(const FUIStyle& Style, float DisplayScale)
{
    if (ImGui::GetCurrentContext() == nullptr)
    {
        return MakeError("The UI needs an ImGui context. Create the ImGui context before the UI context.");
    }
    ENGINE_CHECKF(ImGui::GetIO().UserData == nullptr, "The ImGui context already has a UI context.");

    TUniquePtr<MUIContext> Context(new MUIContext(Style, DisplayScale));
    Context->TextFont = FUIFontLoader::AddTextFont(InterRegularData, static_cast<int32>(sizeof(InterRegularData)), "Inter");
    Context->StrongFont = FUIFontLoader::AddTextFont(InterSemiBoldData, static_cast<int32>(sizeof(InterSemiBoldData)), "Inter SemiBold");
    Context->MonoFont = FUIFontLoader::AddFont(MonoData, static_cast<int32>(sizeof(MonoData)), "JetBrains Mono", FUIFontLoader::ReferenceSize, false);
    if (Context->TextFont == nullptr || Context->StrongFont == nullptr || Context->MonoFont == nullptr)
    {
        return MakeError("Cannot load the UI fonts into the ImGui font atlas.");
    }

    ImGuiIO& Io = ImGui::GetIO();
    Io.FontDefault = Context->TextFont;
    Io.UserData = Context.Get();
    Context->ApplyStyle();
    return Context;
}

MUIContext::MUIContext(const FUIStyle& InStyle, float InDisplayScale)
    : Style(InStyle), DisplayScale(InDisplayScale)
{
}

MUIContext::~MUIContext()
{
    SaveSettings();
    if (ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().UserData == this)
    {
        ImGui::GetIO().UserData = nullptr;
    }
}

void MUIContext::SetPanelsVisible(bool bVisible)
{
    bPanelsVisible = bVisible;
}

void MUIContext::ResetLayout()
{
    bRebuildLayout = true;
}

void MUIContext::FocusPanel(FStringView Id)
{
    Panels.SetOpen(Id, true);
    PanelsToFocus.Add(FString(Id));
}

TResult<void> MUIContext::SetSettingsFile(FStringView Path)
{
    SettingsPath = FString(Path);
    if (!FFileSystem::IsFile(Path))
    {
        SavedPanelRevision = Panels.GetRevision();
        return {};
    }

    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    const toml::parse_result Parsed = toml::parse(Text.GetValue().ToStdString(), SettingsPath.ToStdString());
    if (!Parsed)
    {
        return MakeError("{}:{}: {}. Delete the file to start with the default layout.", Path, Parsed.error().source().begin.line, Parsed.error().description());
    }

    FUIPanelState State;
    const toml::node_view<const toml::node> PanelsTable = Parsed.table()["Panels"];
    if (const toml::array* const Open = PanelsTable["Open"].as_array())
    {
        Open->for_each([&State](const toml::value<std::string>& Id)
            { State.Open.Add(FString(Id.get())); });
    }
    if (const toml::array* const Closed = PanelsTable["Closed"].as_array())
    {
        Closed->for_each([&State](const toml::value<std::string>& Id)
            { State.Closed.Add(FString(Id.get())); });
    }
    Panels.LoadState(State);
    SavedPanelRevision = Panels.GetRevision();
    return {};
}

void MUIContext::SaveSettings()
{
    if (SettingsPath.IsEmpty())
    {
        return;
    }

    const FUIPanelState State = Panels.SaveState();
    toml::array Open;
    for (const FString& Id : State.Open)
    {
        Open.push_back(Id.ToStdString());
    }
    toml::array Closed;
    for (const FString& Id : State.Closed)
    {
        Closed.push_back(Id.ToStdString());
    }
    const toml::table PanelsTable{{"Open", Open}, {"Closed", Closed}};
    const toml::table Root{{"Panels", PanelsTable}};

    std::ostringstream Stream;
    Stream << "# Which panels are open. Written by the application; delete the file to start again\n\n";
    Stream << toml::toml_formatter(Root, toml::format_flags::allow_unicode_strings) << '\n';
    if (const TResult<void> Saved = FFileSystem::CreateDirectories(FPath::GetDirectory(SettingsPath)); Saved.IsError())
    {
        FLog::Warning(LogUI, "{}", Saved.GetError().Message);
        return;
    }
    if (const TResult<void> Saved = FFileSystem::WriteTextFile(SettingsPath, FString(Stream.str())); Saved.IsError())
    {
        FLog::Warning(LogUI, "{}", Saved.GetError().Message);
        return;
    }
    SavedPanelRevision = Panels.GetRevision();
}

void MUIContext::DrawPanels()
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const ImGuiID DockSpaceId = ImHashStr(DockSpaceName);
    if (bRebuildLayout || ImGui::DockBuilderGetNode(DockSpaceId) == nullptr)
    {
        BuildDefaultLayout(DockSpaceId);
        bRebuildLayout = false;
    }
    ImGui::DockSpaceOverViewport(DockSpaceId, Viewport, ImGuiDockNodeFlags_PassthruCentralNode);

    // Panels that registered after the layout was built go where they want to be
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        if (!PlacedPanels.Contains(Panel.Desc.Id))
        {
            const uint32 Node = DockNodes[static_cast<int32>(Panel.Desc.DefaultDock)];
            if (Node != 0 && ImGui::DockBuilderGetNode(Node) != nullptr)
            {
                const FString Name = FString::Format("{}###{}", Panel.Desc.Title, Panel.Desc.Id);
                ImGui::DockBuilderDockWindow(Name.GetCStr(), Node);
            }
            PlacedPanels.Add(Panel.Desc.Id);
        }
    }

    // Copies, so a panel that closes itself does not change the list being drawn
    const TArray<FUIPanel>& List = Panels.GetPanels();
    for (int32 Index = 0; Index < List.Num(); ++Index)
    {
        if (!List[Index].bOpen)
        {
            continue;
        }
        const FUIPanelDesc& Desc = List[Index].Desc;
        const FString Name = FString::Format("{}###{}", Desc.Title, Desc.Id);
        ImGui::SetNextWindowSize(ImVec2(320.0f * GetScale(), 240.0f * GetScale()), ImGuiCond_FirstUseEver);
        const bool bFocus = PanelsToFocus.Contains(Desc.Id);
        if (bFocus)
        {
            ImGui::SetNextWindowFocus();
        }
        bool bOpen = true;
        // Docking places windows through their settings, which live in memory only
        const bool bVisible = ImGui::Begin(Name.GetCStr(), &bOpen);

        // A new window takes focus before docking moves it, so ask again after its first frame
        if (bFocus && !ImGui::IsWindowAppearing())
        {
            PanelsToFocus.Remove(Desc.Id);
        }
        if (bVisible)
        {
            ImGui::PushItemWidth(-FLT_MIN);
            if (Desc.Draw)
            {
                Desc.Draw();
            }
            ImGui::PopItemWidth();
        }
        ImGui::End();
        if (!bOpen)
        {
            Panels.SetOpen(Desc.Id, false);
        }
    }
}

void MUIContext::BuildDefaultLayout(uint32 DockSpaceId)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::DockBuilderRemoveNode(DockSpaceId);
    ImGui::DockBuilderAddNode(DockSpaceId, static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_DockSpace) | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodePos(DockSpaceId, Viewport->WorkPos);
    ImGui::DockBuilderSetNodeSize(DockSpaceId, Viewport->WorkSize);

    // Split only the sides that some panel wants, so no empty areas appear
    bool bWants[7] = {};
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        bWants[static_cast<int32>(Panel.Desc.DefaultDock)] = true;
    }
    const bool bWantsRight = bWants[static_cast<int32>(EUIDock::Right)] || bWants[static_cast<int32>(EUIDock::RightTop)] || bWants[static_cast<int32>(EUIDock::RightBottom)];

    // Each side takes a share of the window, but never less than a readable width
    const float Width = FMath::Max(Viewport->WorkSize.x, 1.0f);
    const float Height = FMath::Max(Viewport->WorkSize.y, 1.0f);
    const float LeftShare = FMath::Clamp(260.0f * GetScale() / Width, 0.22f, 0.45f);
    const float RightShare = FMath::Clamp(300.0f * GetScale() / Width, 0.28f, 0.5f);
    const float BottomShare = FMath::Clamp(180.0f * GetScale() / Height, 0.3f, 0.5f);

    DockNodes.Fill(0);
    ImGuiID Center = DockSpaceId;
    if (bWants[static_cast<int32>(EUIDock::Left)])
    {
        DockNodes[static_cast<int32>(EUIDock::Left)] = ImGui::DockBuilderSplitNode(Center, ImGuiDir_Left, LeftShare, nullptr, &Center);
    }
    if (bWantsRight)
    {
        const ImGuiID Right = ImGui::DockBuilderSplitNode(Center, ImGuiDir_Right, RightShare, nullptr, &Center);
        DockNodes[static_cast<int32>(EUIDock::Right)] = Right;
        DockNodes[static_cast<int32>(EUIDock::RightTop)] = Right;
        DockNodes[static_cast<int32>(EUIDock::RightBottom)] = Right;
        if (bWants[static_cast<int32>(EUIDock::RightTop)] && bWants[static_cast<int32>(EUIDock::RightBottom)])
        {
            ImGuiID Lower = 0;
            const ImGuiID Upper = ImGui::DockBuilderSplitNode(Right, ImGuiDir_Up, 0.4f, nullptr, &Lower);
            DockNodes[static_cast<int32>(EUIDock::RightTop)] = Upper;
            DockNodes[static_cast<int32>(EUIDock::RightBottom)] = Lower;
            DockNodes[static_cast<int32>(EUIDock::Right)] = Upper;
        }
    }
    if (bWants[static_cast<int32>(EUIDock::Bottom)])
    {
        DockNodes[static_cast<int32>(EUIDock::Bottom)] = ImGui::DockBuilderSplitNode(Center, ImGuiDir_Down, BottomShare, nullptr, &Center);
    }
    DockNodes[static_cast<int32>(EUIDock::Center)] = Center;

    PlacedPanels.Clear();
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        const uint32 Node = DockNodes[static_cast<int32>(Panel.Desc.DefaultDock)];
        if (Node != 0)
        {
            const FString Name = FString::Format("{}###{}", Panel.Desc.Title, Panel.Desc.Id);
            ImGui::DockBuilderDockWindow(Name.GetCStr(), Node);
        }
        PlacedPanels.Add(Panel.Desc.Id);
    }
    ImGui::DockBuilderFinish(DockSpaceId);
}

void MUIContext::SetStyle(const FUIStyle& InStyle)
{
    Style = InStyle;
    ApplyStyle();
}

void MUIContext::SetDisplayScale(float InDisplayScale)
{
    ENGINE_CHECKF(InDisplayScale > 0.0f, "The display scale must be positive.");
    DisplayScale = InDisplayScale;
    ApplyStyle();
}

void MUIContext::Notify(EUINotify Kind, FStringView Text)
{
    if (Notifications.Num() >= MaxNotifications)
    {
        Notifications.RemoveAt(0);
    }
    FNotification Notification;
    Notification.Kind = Kind;
    Notification.Text = FString(Text);
    Notification.TimeLeft = Kind == EUINotify::Error ? ErrorNotificationSeconds : NotificationSeconds;
    Notifications.Add(MoveTemp(Notification));
}

void MUIContext::DrawOverlays()
{
    if (bPanelsVisible && Panels.HasOpenPanels())
    {
        DrawPanels();
    }
    if (Panels.GetRevision() != SavedPanelRevision)
    {
        SaveSettings();
    }

    const float DeltaTime = ImGui::GetIO().DeltaTime;
    for (int32 Index = Notifications.Num() - 1; Index >= 0; --Index)
    {
        Notifications[Index].TimeLeft -= DeltaTime;
        if (Notifications[Index].TimeLeft <= 0.0f)
        {
            Notifications.RemoveAt(Index);
        }
    }
    if (Notifications.IsEmpty())
    {
        return;
    }

    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const float Margin = 12.0f * GetScale();
    ImGui::SetNextWindowPos(ImVec2(Viewport->WorkPos.x + Viewport->WorkSize.x - Margin, Viewport->WorkPos.y + Viewport->WorkSize.y - Margin), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(Style.Colors.Raised));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Style.Colors.ControlLine));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 5.0f * GetScale());
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings
        | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("##Notifications", nullptr, Flags))
    {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 320.0f * GetScale());
        for (const FNotification& Notification : Notifications)
        {
            switch (Notification.Kind)
            {
            case EUINotify::Info:    FUI::Message(EUITone::Accent, Notification.Text); break;
            case EUINotify::Success: FUI::Message(EUITone::Ok, Notification.Text); break;
            case EUINotify::Warning: FUI::Message(EUITone::Warning, Notification.Text); break;
            case EUINotify::Error:   FUI::Message(EUITone::Error, Notification.Text); break;
            }
        }
        ImGui::PopTextWrapPos();
    }
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
}

void MUIContext::ApplyStyle()
{
    const FUIMetrics& Metrics = Style.Metrics;
    const FUIColors& Colors = Style.Colors;

    ImGuiStyle& Target = ImGui::GetStyle();
    Target = ImGuiStyle();
    Target.WindowPadding = FUIImGui::ToVec2(Metrics.WindowPadding);
    Target.FramePadding = FUIImGui::ToVec2(Metrics.FramePadding);
    Target.ItemSpacing = FUIImGui::ToVec2(Metrics.ItemSpacing);
    Target.ItemInnerSpacing = ImVec2(4.0f, 4.0f);
    Target.CellPadding = FUIImGui::ToVec2(Metrics.CellPadding);
    Target.IndentSpacing = 14.0f;
    Target.ScrollbarSize = Metrics.ScrollbarSize;
    Target.ScrollbarRounding = Metrics.ScrollbarSize * 0.5f;
    Target.GrabMinSize = 8.0f;
    Target.WindowRounding = 0.0f;
    Target.ChildRounding = Metrics.Rounding + 2.0f;
    Target.PopupRounding = Metrics.Rounding + 1.0f;
    Target.FrameRounding = Metrics.Rounding;
    Target.GrabRounding = Metrics.Rounding;
    Target.TabRounding = Metrics.Rounding;
    Target.WindowBorderSize = 1.0f;
    Target.ChildBorderSize = 1.0f;
    Target.PopupBorderSize = 1.0f;
    Target.FrameBorderSize = 1.0f;
    Target.TabBorderSize = 0.0f;
    Target.TabBarBorderSize = 1.0f;
    Target.TabBarOverlineSize = 2.0f;
    Target.FontSizeBase = FUIFontLoader::TextLineHeight(Metrics.TextSize);

    // Selected rows show the accent at 22% opacity
    const FColor Selected = Colors.Accent.WithAlpha(56);
    ImVec4* const Slots = Target.Colors;
    Slots[ImGuiCol_Text] = FUIImGui::ToVec4(Colors.Text);
    Slots[ImGuiCol_TextDisabled] = FUIImGui::ToVec4(Colors.TextFaint);
    Slots[ImGuiCol_WindowBg] = FUIImGui::ToVec4(Colors.Panel);
    Slots[ImGuiCol_ChildBg] = FUIImGui::ToVec4(FColor::Transparent());
    Slots[ImGuiCol_PopupBg] = FUIImGui::ToVec4(Colors.Raised);
    Slots[ImGuiCol_Border] = FUIImGui::ToVec4(Colors.Line);
    Slots[ImGuiCol_BorderShadow] = FUIImGui::ToVec4(FColor::Transparent());
    Slots[ImGuiCol_FrameBg] = FUIImGui::ToVec4(Colors.Field);
    Slots[ImGuiCol_FrameBgHovered] = FUIImGui::ToVec4(Colors.PanelHeader);
    Slots[ImGuiCol_FrameBgActive] = FUIImGui::ToVec4(Colors.Field);
    Slots[ImGuiCol_TitleBg] = FUIImGui::ToVec4(Colors.Chrome);
    Slots[ImGuiCol_TitleBgActive] = FUIImGui::ToVec4(Colors.Chrome);
    Slots[ImGuiCol_TitleBgCollapsed] = FUIImGui::ToVec4(Colors.Chrome);
    Slots[ImGuiCol_MenuBarBg] = FUIImGui::ToVec4(Colors.Chrome);
    Slots[ImGuiCol_ScrollbarBg] = FUIImGui::ToVec4(FColor::Transparent());
    Slots[ImGuiCol_ScrollbarGrab] = FUIImGui::ToVec4(Colors.Line);
    Slots[ImGuiCol_ScrollbarGrabHovered] = FUIImGui::ToVec4(Colors.ControlLine);
    Slots[ImGuiCol_ScrollbarGrabActive] = FUIImGui::ToVec4(Colors.TextFaint);
    Slots[ImGuiCol_CheckMark] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_CheckboxSelectedBg] = FUIImGui::ToVec4(Colors.Field);
    Slots[ImGuiCol_SliderGrab] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_SliderGrabActive] = FUIImGui::ToVec4(FColor::Lerp(Colors.Accent, FColor::White(), 0.25f));
    Slots[ImGuiCol_Button] = FUIImGui::ToVec4(Colors.Control);
    Slots[ImGuiCol_ButtonHovered] = FUIImGui::ToVec4(FColor::Lerp(Colors.Control, FColor::White(), 0.06f));
    Slots[ImGuiCol_ButtonActive] = FUIImGui::ToVec4(Colors.ControlActive);
    Slots[ImGuiCol_Header] = FUIImGui::ToVec4(Selected);
    Slots[ImGuiCol_HeaderHovered] = FUIImGui::ToVec4(Colors.Hover);
    Slots[ImGuiCol_HeaderActive] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(77));
    Slots[ImGuiCol_Separator] = FUIImGui::ToVec4(Colors.LineSoft);
    Slots[ImGuiCol_SeparatorHovered] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(150));
    Slots[ImGuiCol_SeparatorActive] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_ResizeGrip] = FUIImGui::ToVec4(FColor::Transparent());
    Slots[ImGuiCol_ResizeGripHovered] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(100));
    Slots[ImGuiCol_ResizeGripActive] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_InputTextCursor] = FUIImGui::ToVec4(Colors.Text);
    Slots[ImGuiCol_Tab] = FUIImGui::ToVec4(Colors.PanelHeader);
    Slots[ImGuiCol_TabHovered] = FUIImGui::ToVec4(Colors.Hover);
    Slots[ImGuiCol_TabSelected] = FUIImGui::ToVec4(Colors.Panel);
    Slots[ImGuiCol_TabSelectedOverline] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_TabDimmed] = FUIImGui::ToVec4(Colors.PanelHeader);
    Slots[ImGuiCol_TabDimmedSelected] = FUIImGui::ToVec4(Colors.Panel);
    Slots[ImGuiCol_TabDimmedSelectedOverline] = FUIImGui::ToVec4(Colors.Line);
    Slots[ImGuiCol_DockingPreview] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(120));
    Slots[ImGuiCol_DockingEmptyBg] = FUIImGui::ToVec4(Colors.Base);
    Slots[ImGuiCol_PlotLines] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_PlotLinesHovered] = FUIImGui::ToVec4(Colors.Warning);
    Slots[ImGuiCol_PlotHistogram] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_PlotHistogramHovered] = FUIImGui::ToVec4(Colors.Warning);
    Slots[ImGuiCol_TableHeaderBg] = FUIImGui::ToVec4(Colors.Section);
    Slots[ImGuiCol_TableBorderStrong] = FUIImGui::ToVec4(Colors.Line);
    Slots[ImGuiCol_TableBorderLight] = FUIImGui::ToVec4(Colors.LineSoft);
    Slots[ImGuiCol_TableRowBg] = FUIImGui::ToVec4(Colors.Panel);
    Slots[ImGuiCol_TableRowBgAlt] = FUIImGui::ToVec4(Colors.RowAlt);
    Slots[ImGuiCol_TextLink] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_TextSelectedBg] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(90));
    Slots[ImGuiCol_TreeLines] = FUIImGui::ToVec4(Colors.Line);
    Slots[ImGuiCol_DragDropTarget] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_DragDropTargetBg] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(40));
    Slots[ImGuiCol_UnsavedMarker] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_NavCursor] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_NavWindowingHighlight] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(180));
    Slots[ImGuiCol_NavWindowingDimBg] = FUIImGui::ToVec4(FColor::Black().WithAlpha(120));
    Slots[ImGuiCol_ModalWindowDimBg] = FUIImGui::ToVec4(FColor::Black().WithAlpha(140));

    Target.ScaleAllSizes(GetScale());
    Target.FontScaleDpi = GetScale();
}

ImFont* MUIContext::GetFont(EUIFont Font) const
{
    switch (Font)
    {
    case EUIFont::Text:    return TextFont;
    case EUIFont::Strong:  return StrongFont;
    case EUIFont::Mono:    return MonoFont;
    case EUIFont::Title:   return StrongFont;
    case EUIFont::Section: return StrongFont;
    }
    return TextFont;
}

float MUIContext::GetFontSize(EUIFont Font) const
{
    switch (Font)
    {
    case EUIFont::Text:    return FUIFontLoader::TextLineHeight(Style.Metrics.TextSize);
    case EUIFont::Strong:  return FUIFontLoader::TextLineHeight(Style.Metrics.TextSize);
    case EUIFont::Mono:    return FUIFontLoader::MonoLineHeight(Style.Metrics.MonoSize);
    case EUIFont::Title:   return FUIFontLoader::TextLineHeight(Style.Metrics.TitleSize);
    case EUIFont::Section: return FUIFontLoader::TextLineHeight(Style.Metrics.SectionSize);
    }
    return FUIFontLoader::TextLineHeight(Style.Metrics.TextSize);
}

MUIContext& MUIContext::Get()
{
    MUIContext* const Context = static_cast<MUIContext*>(ImGui::GetIO().UserData);
    ENGINE_CHECKF(Context != nullptr, "A UI widget was drawn without a UI context. The application creates it after the ImGui context.");
    return *Context;
}
