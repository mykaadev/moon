#include "UI/MUIContext.h"

#include "FileSystem/Library/FFileSystem.h"
#include "UI/Library/FUIFonts.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"

#include <imgui_impl_sdl3.h>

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
    Context->TextFont = FUIFonts::AddTextFont();
    Context->StrongFont = FUIFonts::AddStrongFont();
    Context->MonoFont = FUIFonts::AddMonoFont();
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
    const FUIFont Font{.Font = FUIFonts::AddFileFont(*FileFontData.Last())};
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
    SaveSettingsWhenSettled();
    ExpireNotifications();
    if (!Notifications.IsEmpty())
    {
        DrawNotifications();
    }
}

void MUIContext::SaveSettingsWhenSettled()
{
    if (Panels.GetRevision() != SavedPanelRevision)
    {
        bSettingsDirty = true;
    }
    if (!bSettingsDirty)
    {
        return;
    }
    SecondsDirty += ImGui::GetIO().DeltaTime;
    if (SecondsDirty >= SaveDelaySeconds)
    {
        SaveSettings();
    }
}

void MUIContext::ExpireNotifications()
{
    const float DeltaTime = ImGui::GetIO().DeltaTime;
    for (int32 Index = Notifications.Num() - 1; Index >= 0; --Index)
    {
        Notifications[Index].TimeLeft -= DeltaTime;
        if (Notifications[Index].TimeLeft <= 0.0f)
        {
            Notifications.RemoveAt(Index);
        }
    }
}

void MUIContext::DrawNotifications() const
{
    // One card per notification, newest at the bottom, in the bottom-right corner
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const float Scale = GetScale();
    const float Margin = 12.0f * Scale;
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
        const float WrapWidth = NotificationWrapWidth * Scale;
        float TextWidth = 0.0f;
        for (const FNotification& Notification : Notifications)
        {
            TextWidth = FMath::Max(TextWidth, ImGui::CalcTextSize(Notification.Text.GetCStr(), nullptr, false, WrapWidth).x);
        }
        for (const FNotification& Notification : Notifications)
        {
            DrawNotificationCard(Notification, TextWidth);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
}

void MUIContext::DrawNotificationCard(const FNotification& Notification, float TextWidth) const
{
    const float Scale = GetScale();
    const float WrapWidth = NotificationWrapWidth * Scale;
    const ImVec2 Padding(9.0f * Scale, 7.0f * Scale);
    const float DotSize = 7.0f * Scale;
    const float DotGap = 6.0f * Scale;
    const float Rounding = 4.0f * Scale;
    const ImVec2 TextSize = ImGui::CalcTextSize(Notification.Text.GetCStr(), nullptr, false, WrapWidth);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + Padding.x * 2.0f + DotSize + DotGap + TextWidth, Min.y + TextSize.y + Padding.y * 2.0f);
    const float LineMiddle = Min.y + Padding.y + ImGui::GetTextLineHeight() * 0.5f;
    const FColor Border = Notification.Kind == EUINotify::Error ? Style.Colors.DangerLine : Style.Colors.PopupLine;
    const FColor Dot = FUIStyles::GetToneColor(Style, GetNotifyTone(Notification.Kind));
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Style.Colors.Raised), Rounding);
    DrawList->AddRect(Min, Max, FUIImGui::ToU32(Border), Rounding);
    DrawList->AddCircleFilled(ImVec2(Min.x + Padding.x + DotSize * 0.5f, LineMiddle), DotSize * 0.5f, FUIImGui::ToU32(Dot));
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(Min.x + Padding.x + DotSize + DotGap, Min.y + Padding.y), FUIImGui::ToU32(Style.Colors.Text), Notification.Text.GetCStr(),
        nullptr, WrapWidth);
    ImGui::Dummy(ImVec2(Max.x - Min.x, Max.y - Min.y));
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
    ImGui::GetStyle() = FUIImGui::ToStyle(Style, GetScale());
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
    case EUIFont::Text:      return FUIFonts::TextLineHeight(Style.Metrics.TextSize);
    case EUIFont::Strong:    return FUIFonts::TextLineHeight(Style.Metrics.TextSize);
    case EUIFont::Mono:      return FUIFonts::MonoLineHeight(Style.Metrics.MonoSize);
    case EUIFont::Title:     return FUIFonts::TextLineHeight(Style.Metrics.TitleSize);
    case EUIFont::Section:   return FUIFonts::TextLineHeight(Style.Metrics.SectionSize);
    case EUIFont::Small:     return FUIFonts::TextLineHeight(Style.Metrics.SmallSize);
    case EUIFont::MonoSmall: return FUIFonts::MonoLineHeight(Style.Metrics.MonoSmallSize);
    }
    return FUIFonts::TextLineHeight(Style.Metrics.TextSize);
}

MUIContext& MUIContext::Get()
{
    MUIContext* const Context = static_cast<MUIContext*>(ImGui::GetIO().UserData);
    ENGINE_CHECKF(Context != nullptr, "A UI widget was drawn without a UI context. The application creates it after the ImGui context.");
    return *Context;
}
