#include "UI/MUIContext.h"

#include "FileSystem/Library/FFileSystem.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"

#include <imgui_impl_sdl3.h>

#include <cstdio>

// The fonts are compiled into the program, so every application has them without files
static constexpr unsigned char InterRegularData[] = {
#embed "../../Resources/Fonts/Inter-Regular.ttf"
};

static constexpr unsigned char InterSemiBoldData[] = {
#embed "../../Resources/Fonts/Inter-SemiBold.ttf"
};

static constexpr unsigned char MonoData[] = {
#embed "../../Resources/Fonts/JetBrainsMono-Regular.ttf"
};

static constexpr unsigned char IconData[] = {
#embed "../../Resources/Fonts/LucideIcons.ttf"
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

TResult<TUniquePtr<MUIContext>> MUIContext::Create(MSettings& Settings, SDL_Window* Window, float DisplayScale)
{
    IMGUI_CHECKVERSION();
    TUniquePtr<MUIContext> Context(new MUIContext(Settings, DisplayScale));
    Context->ImGuiState = ImGui::CreateContext();
    ImGuiIO& Io = ImGui::GetIO();
    Io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    Io.IniFilename = nullptr;
    Context->RegisterSettings();
    Context->Style = Context->MakeSettingsStyle();
    Context->TextFont = FUIFontLoader::AddTextFont(InterRegularData, static_cast<int32>(sizeof(InterRegularData)), "Inter");
    Context->StrongFont = FUIFontLoader::AddTextFont(InterSemiBoldData, static_cast<int32>(sizeof(InterSemiBoldData)), "Inter SemiBold");
    Context->MonoFont = FUIFontLoader::AddFont(MonoData, static_cast<int32>(sizeof(MonoData)), "JetBrains Mono", FUIFontLoader::ReferenceSize, false);
    if (Context->TextFont == nullptr || Context->StrongFont == nullptr || Context->MonoFont == nullptr)
    {
        return MakeError("Cannot load the UI fonts into the ImGui font atlas.");
    }

    Io.FontDefault = Context->TextFont;
    Io.UserData = Context.Get();
    Context->ApplyStyle();
    if (!ImGui_ImplSDL3_InitForVulkan(Window))
    {
        return MakeError("Cannot start the ImGui platform backend.");
    }
    Context->bPlatformStarted = true;
    return Context;
}

MUIContext::MUIContext(MSettings& InSettings, float InDisplayScale)
    : Settings(&InSettings), DisplayScale(InDisplayScale)
{
}

MUIContext::~MUIContext()
{
    SaveSettings();
    Settings->Unregister("ui.Density");
    Settings->Unregister("ui.Scale");
    if (bPlatformStarted)
    {
        ImGui_ImplSDL3_Shutdown();
    }
    ImGui::DestroyContext(ImGuiState);
}

void MUIContext::BeginFrame()
{
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

ImDrawData* MUIContext::EndFrame()
{
    DrawOverlays();
    ImGui::Render();
    return ImGui::GetDrawData();
}

void MUIContext::ProcessEvent(const SDL_Event& Event)
{
    ImGui_ImplSDL3_ProcessEvent(&Event);
}

void MUIContext::AddMousePosition(FVector2 Position)
{
    ImGui::GetIO().AddMousePosEvent(Position.X, Position.Y);
}

void MUIContext::AddMouseButton(bool bRight, bool bDown)
{
    ImGui::GetIO().AddMouseButtonEvent(bRight ? ImGuiMouseButton_Right : ImGuiMouseButton_Left, bDown);
}

void MUIContext::SetStyle(const FUIStyle& InStyle)
{
    Style = InStyle;
    ApplyStyle();
}

void MUIContext::SetDensity(EUIDensity Density)
{
    SetUserValue("ui.Density", FUIStyles::GetDensityName(Density));
}

void MUIContext::SetScale(float Scale)
{
    SetUserValue("ui.Scale", FString::Format("{}", FMath::Clamp(Scale, FUIStyles::MinScale, FUIStyles::MaxScale)));
}

void MUIContext::RegisterSettings()
{
    TArray<FString> DensityNames;
    for (const EUIDensity Density : FUIStyles::GetDensities())
    {
        DensityNames.Add(FString(FUIStyles::GetDensityName(Density)));
    }
    DensitySetting = Settings->Register<FString>({
                                                     .Name = "ui.Density",
                                                     .Description = "Compact or comfortable rows in tool panels",
                                                     .Options = DensityNames,
                                                     .OnChanged = [this]()
                                                     {
                                                         SetStyle(MakeSettingsStyle());
                                                     },
                                                 },
        FString(FUIStyles::GetDensityName(EUIDensity::Compact)));
    ScaleSetting = Settings->Register<float>({
                                                 .Name = "ui.Scale",
                                                 .Description = "The size of tool panels on top of the display scale, such as 1.25",
                                                 .OnChanged = [this]()
                                                 {
                                                     SetStyle(MakeSettingsStyle());
                                                 },
                                             },
        1.0f);
}

FUIStyle MUIContext::MakeSettingsStyle() const
{
    const EUIDensity Density = FUIStyles::FindDensity(DensitySetting.Get()).Get(EUIDensity::Compact);
    return FUIStyles::Make(Density, FMath::Clamp(ScaleSetting.Get(), FUIStyles::MinScale, FUIStyles::MaxScale));
}

void MUIContext::SetUserValue(FStringView Name, FStringView Value)
{
    if (const TResult<void> Set = Settings->SetValue(Name, Value, ESettingLayer::User); Set.IsError())
    {
        Notify(EUINotify::Error, Set.GetError().Message);
        return;
    }

    // Automated runs have no user file, and keep the change for this run only
    if (Settings->GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    if (const TResult<void> Saved = Settings->SaveFile(ESettingLayer::User); Saved.IsError())
    {
        Notify(EUINotify::Error, Saved.GetError().Message);
    }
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

FUIFont MUIContext::FindOrAddFont(FStringView Path)
{
    if (const FUIFont* const Found = FileFonts.Find(FString(Path)))
    {
        return *Found;
    }
    TResult<TArray<uint8>> Data = FFileSystem::ReadBinaryFile(Path);
    if (Data.IsError())
    {
        return {};
    }
    FileFontData.Add(MakeUnique<TArray<uint8>>(Data.StealValue()));
    const TArray<uint8>& Bytes = *FileFontData.Last();
    const FUIFont Font{.Font = FUIFontLoader::AddFont(Bytes.GetData(), Bytes.Num(), "Game", FUIFontLoader::ReferenceSize, false)};
    FileFonts.Add(FString(Path), Font);
    return Font;
}

void MUIContext::DrawOverlays()
{
    if (bPanelsVisible && Panels.HasOpenPanels())
    {
        DrawPanels();
    }
    DrawSaveLayoutDialog();

    // Write the layout file a moment after the last change, not on every frame of a drag
    if (Panels.GetRevision() != SavedPanelRevision)
    {
        bSettingsDirty = true;
    }
    if (bSettingsDirty)
    {
        SecondsDirty += ImGui::GetIO().DeltaTime;
        if (SecondsDirty >= SaveDelaySeconds)
        {
            SaveSettings();
        }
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

    // One card per notification, newest at the bottom, in the bottom-right corner
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const float Scale = GetScale();
    const float Margin = 12.0f * Scale;
    const float WrapWidth = 320.0f * Scale;
    const ImVec2 Padding(9.0f * Scale, 7.0f * Scale);
    const float DotSize = 7.0f * Scale;
    const float DotGap = 6.0f * Scale;
    ImGui::SetNextWindowPos(ImVec2(Viewport->WorkPos.x + Viewport->WorkSize.x - Margin, Viewport->WorkPos.y + Viewport->WorkSize.y - Margin), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, FUIImGui::ToVec4(FColor::Transparent()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 6.0f * Scale));
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings
        | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("##Notifications", nullptr, Flags))
    {
        // The cards share the width of the longest message
        float TextWidth = 0.0f;
        for (const FNotification& Notification : Notifications)
        {
            TextWidth = FMath::Max(TextWidth, ImGui::CalcTextSize(Notification.Text.GetCStr(), nullptr, false, WrapWidth).x);
        }
        const float CardWidth = Padding.x * 2.0f + DotSize + DotGap + TextWidth;
        ImDrawList* const DrawList = ImGui::GetWindowDrawList();
        for (const FNotification& Notification : Notifications)
        {
            const ImVec2 TextSize = ImGui::CalcTextSize(Notification.Text.GetCStr(), nullptr, false, WrapWidth);
            const ImVec2 Min = ImGui::GetCursorScreenPos();
            const ImVec2 Max(Min.x + CardWidth, Min.y + TextSize.y + Padding.y * 2.0f);
            const bool bError = Notification.Kind == EUINotify::Error;
            const float Rounding = 4.0f * Scale;
            DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Style.Colors.Raised), Rounding);
            DrawList->AddRect(Min, Max, FUIImGui::ToU32(bError ? Style.Colors.DangerLine : Style.Colors.PopupLine), Rounding);
            const float LineMiddle = Min.y + Padding.y + ImGui::GetTextLineHeight() * 0.5f;
            DrawList->AddCircleFilled(ImVec2(Min.x + Padding.x + DotSize * 0.5f, LineMiddle), DotSize * 0.5f, FUIImGui::ToU32(FUIStyles::GetToneColor(Style, GetNotifyTone(Notification.Kind))));
            DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(Min.x + Padding.x + DotSize + DotGap, Min.y + Padding.y), FUIImGui::ToU32(Style.Colors.Text),
                Notification.Text.GetCStr(), nullptr, WrapWidth);
            ImGui::Dummy(ImVec2(Max.x - Min.x, Max.y - Min.y));
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
}

EUITone MUIContext::GetNotifyTone(EUINotify Kind)
{
    switch (Kind)
    {
    case EUINotify::Info:    return EUITone::Accent;
    case EUINotify::Success: return EUITone::Ok;
    case EUINotify::Warning: return EUITone::Warning;
    case EUINotify::Error:   return EUITone::Error;
    }
    return EUITone::Accent;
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
    Slots[ImGuiCol_TabDimmedSelectedOverline] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_DockingPreview] = FUIImGui::ToVec4(Colors.Accent.WithAlpha(120));
    Slots[ImGuiCol_DockingEmptyBg] = FUIImGui::ToVec4(Colors.Base);
    Slots[ImGuiCol_PlotLines] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_PlotLinesHovered] = FUIImGui::ToVec4(Colors.Warning);
    Slots[ImGuiCol_PlotHistogram] = FUIImGui::ToVec4(Colors.Accent);
    Slots[ImGuiCol_PlotHistogramHovered] = FUIImGui::ToVec4(Colors.Warning);
    Slots[ImGuiCol_TableHeaderBg] = FUIImGui::ToVec4(Colors.PanelHeader);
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
    case EUIFont::Text:      return TextFont;
    case EUIFont::Strong:    return StrongFont;
    case EUIFont::Mono:      return MonoFont;
    case EUIFont::Title:     return StrongFont;
    case EUIFont::Section:   return StrongFont;
    case EUIFont::Small:     return TextFont;
    case EUIFont::MonoSmall: return MonoFont;
    }
    return TextFont;
}

float MUIContext::GetFontSize(EUIFont Font) const
{
    switch (Font)
    {
    case EUIFont::Text:      return FUIFontLoader::TextLineHeight(Style.Metrics.TextSize);
    case EUIFont::Strong:    return FUIFontLoader::TextLineHeight(Style.Metrics.TextSize);
    case EUIFont::Mono:      return FUIFontLoader::MonoLineHeight(Style.Metrics.MonoSize);
    case EUIFont::Title:     return FUIFontLoader::TextLineHeight(Style.Metrics.TitleSize);
    case EUIFont::Section:   return FUIFontLoader::TextLineHeight(Style.Metrics.SectionSize);
    case EUIFont::Small:     return FUIFontLoader::TextLineHeight(Style.Metrics.SmallSize);
    case EUIFont::MonoSmall: return FUIFontLoader::MonoLineHeight(Style.Metrics.MonoSmallSize);
    }
    return FUIFontLoader::TextLineHeight(Style.Metrics.TextSize);
}

MUIContext& MUIContext::Get()
{
    MUIContext* const Context = static_cast<MUIContext*>(ImGui::GetIO().UserData);
    ENGINE_CHECKF(Context != nullptr, "A UI widget was drawn without a UI context. The application creates it after the ImGui context.");
    return *Context;
}
