#include "UI/MUIContext.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Platform/MWindow.h"
#include "UI/Library/FUIFonts.h"
#include "UI/Library/FUIIconFiles.h"
#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIIcons.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIOverlays.h"

#include <SDL3/SDL_events.h>
#include <imgui_impl_sdl3.h>
#include <imgui_internal.h>

static constexpr FLogCategory LogUI = FLogCategory("UI");

TResult<TUniquePtr<MUIContext>> MUIContext::Create(MSettings& Settings, MUIPanelRegistry& Panels, MWindow& Window)
{
    IMGUI_CHECKVERSION();
    TUniquePtr<MUIContext> Context(new MUIContext(Settings, Panels, Window.GetUIScale()));
    Context->ImGuiState = ImGui::CreateContext();
    ImGuiIO& Io = ImGui::GetIO();
    Io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    Io.IniFilename = nullptr;

    // Ctrl Tab belongs to the program, which shows its next document with it
    ImGui::GetCurrentContext()->ConfigNavWindowingKeyNext = ImGuiKey_None;
    ImGui::GetCurrentContext()->ConfigNavWindowingKeyPrev = ImGuiKey_None;
    Context->RegisterSettings();
    Context->LoadUserColors();
    Context->Style = Context->MakeSettingsStyle();
    Io.Fonts->UserData = Context->Icons.Get();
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
    if (!ImGui_ImplSDL3_InitForVulkan(Window.GetPlatformHandle()))
    {
        return MakeError("Cannot start the ImGui platform backend.");
    }
    Context->PlatformWindow = &Window;
    MUIContext* const Listener = Context.Get();
    Context->EventListenerId = Window.AddEventListener([Listener](const SDL_Event& Event)
    {
        Listener->OnWindowEvent(Event);
    });
    return Context;
}

MUIContext::MUIContext(MSettings& InSettings, MUIPanelRegistry& InPanels, float InDisplayScale)
    : Settings(&InSettings), Icons(MakeUnique<MUIIcons>(FUIIconFiles::GetAll())), DisplayScale(InDisplayScale), Panels(InPanels)
{
    CurrentLayout.Name = "Default";
}

MUIContext::~MUIContext()
{
    SaveSettings();
    Settings->Unregister("ui.Scale");
    if (PlatformWindow != nullptr)
    {
        PlatformWindow->RemoveEventListener(EventListenerId);
        PlatformWindow->SetInputTaken(false, false);
        ImGui_ImplSDL3_Shutdown();
    }
    ImGui::DestroyContext(ImGuiState);
}

void MUIContext::BeginFrame()
{
    ImGui_ImplSDL3_NewFrame();
    bPassesMouse = false;
    FramesSinceGame = bGameInPanel ? FMath::Min(FramesSinceGame + 1, 2) : 0;

    // A press that leaves a field waits one frame, so the field writes before anything changes
    ImGuiContext& Frame = *ImGui::GetCurrentContext();
    ImVector<ImGuiInputEvent> Waiting;
    const int32 Press = FindLeavingPress();
    bPressWaits = Press != IndexNone;
    if (bPressWaits)
    {
        for (int32 Index = Press; Index < Frame.InputEventsQueue.Size; ++Index)
        {
            Waiting.push_back(Frame.InputEventsQueue[Index]);
        }
        Frame.InputEventsQueue.resize(Press);
    }
    ImGui::NewFrame();
    if (bPressWaits)
    {
        ImGui::ClearActiveID();
        for (const ImGuiInputEvent& Event : Waiting)
        {
            Frame.InputEventsQueue.push_back(Event);
        }
    }

    // Esc puts a dragged thing back where it came from
    if (ImGui::GetDragDropPayload() != nullptr && ImGui::IsKeyPressed(ImGuiKey_Escape, false))
    {
        ImGui::ClearDragDrop();
    }
    Recorder.BeginFrame();
}

int32 MUIContext::FindLeavingPress()
{
    const ImGuiContext& Frame = *ImGui::GetCurrentContext();
    if (Frame.ActiveId == 0 || Frame.InputTextState.ID != Frame.ActiveId)
    {
        return IndexNone;
    }

    // A press on the field itself only moves its caret
    ImRect Field;
    if (Frame.NavId == Frame.ActiveId && Frame.ActiveIdWindow != nullptr)
    {
        Field = ImGui::WindowRectRelToAbs(Frame.ActiveIdWindow, Frame.ActiveIdWindow->NavRectRel[Frame.NavLayer]);
    }
    ImVec2 Mouse = ImGui::GetMousePos();
    for (int32 Index = 0; Index < Frame.InputEventsQueue.Size; ++Index)
    {
        const ImGuiInputEvent& Event = Frame.InputEventsQueue[Index];
        if (Event.Type == ImGuiInputEventType_MousePos)
        {
            Mouse = ImVec2(Event.MousePos.PosX, Event.MousePos.PosY);
        }
        else if (Event.Type == ImGuiInputEventType_MouseButton && Event.MouseButton.Down && !Field.Contains(Mouse))
        {
            return Index;
        }
    }
    return IndexNone;
}

ImDrawData* MUIContext::EndFrame()
{
    // Esc closes an open menu or ends a drag before it does anything else
    if (ImGui::GetDragDropPayload() != nullptr
        || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
    {
        SUI::HoldShortcut("Esc");
    }
    DrawOverlays();
    ImGui::Render();
    return ImGui::GetDrawData();
}

void MUIContext::OnWindowEvent(const SDL_Event& Event)
{
    if (Event.type == SDL_EVENT_WINDOW_FOCUS_GAINED)
    {
        ReloadIcons();
    }

    // The listeners after the UI skip the presses it keeps; a game's picture in a panel passes them on
    const ImGuiIO& IO = ImGui::GetIO();
    PlatformWindow->SetInputTaken(IO.WantCaptureKeyboard, IO.WantCaptureMouse && !bPassesMouse);
    if (!PlatformWindow->IsHoldingMouse() || Event.type != SDL_EVENT_MOUSE_MOTION)
    {
        ImGui_ImplSDL3_ProcessEvent(&Event);
    }
}

void MUIContext::ReloadIcons()
{
    if (Icons->ForgetChanged())
    {
        ImFontAtlasFontDiscardBakes(ImGui::GetIO().Fonts, TextFont, 0);
        ImFontAtlasFontDiscardBakes(ImGui::GetIO().Fonts, StrongFont, 0);
    }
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

void MUIContext::SetScale(float Scale)
{
    const FString Value = FString::Format("{}", FMath::Clamp(Scale, FUIStyles::MinScale, FUIStyles::MaxScale));
    if (const TResult<void> Set = Settings->SetAndSave("ui.Scale", Value, ESettingLayer::User); Set.IsError())
    {
        Notify(EUINotify::Error, Set.GetError().Message);
    }
}

void MUIContext::RegisterSettings()
{
    FSettingDesc ScaleDesc;
    ScaleDesc.Name = "ui.Scale";
    ScaleDesc.Description = "The size of tool panels on top of the display scale, such as 1.25";
    ScaleDesc.Section = FString(SettingsSection);
    ScaleDesc.bPreference = true;
    ScaleDesc.OnChanged = [this]()
    {
        SetStyle(MakeSettingsStyle());
    };
    ScaleSetting = Settings->Register<float>(ScaleDesc, 1.0f);
}

FUIStyle MUIContext::MakeSettingsStyle() const
{
    FUIStyle Made = FUIStyles::Make(FMath::Clamp(ScaleSetting.Get(), FUIStyles::MinScale, FUIStyles::MaxScale));
    Made.Colors = UserColors;
    return Made;
}

void MUIContext::SetUserColors(const FUIColors& Colors)
{
    UserColors = Colors;
    Style.Colors = Colors;
    ApplyStyle();

    // A picker gives new colors in each frame of a drag, so the wait starts again
    bColorsDirty = true;
    bSettingsDirty = true;
    SecondsDirty = 0.0f;
}

void MUIContext::ResetUserColors()
{
    SetUserColors(FUIColors());
}

void MUIContext::LoadUserColors()
{
    const FString File = GetUserColorsFile();
    if (File.IsEmpty() || !FFileSystem::IsFile(File))
    {
        return;
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File);
    FUIColors Read;
    if (Text.IsError() || FPropertyText::ReadDocument(FReflection::GetStruct<FUIColors>(), &Read, Text.GetValue(), "Colors").IsError())
    {
        // A broken file leaves the default colors, and the next change writes it again
        return;
    }
    UserColors = Read;
}

void MUIContext::SaveUserColors()
{
    bColorsDirty = false;
    const FString File = GetUserColorsFile();
    if (File.IsEmpty())
    {
        return;
    }
    const FStructInfo& Struct = FReflection::GetStruct<FUIColors>();
    const FUIColors Defaults;
    if (FPropertyText::WriteDifferences(Struct, &UserColors, &Defaults).IsEmpty())
    {
        if (FFileSystem::IsFile(File))
        {
            static_cast<void>(FFileSystem::DeleteFile(File));
        }
        return;
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(File, FPropertyText::WriteDocument(Struct, &UserColors, "Colors")); Written.IsError())
    {
        // No message shows anymore when the UI ends, so the log has it too
        FLog::Warning(LogUI, "{}", Written.GetError().Message);
        Notify(EUINotify::Error, Written.GetError().Message);
    }
}

FString MUIContext::GetUserColorsFile() const
{
    const FString& UserFile = Settings->GetFile(ESettingLayer::User);
    return UserFile.IsEmpty() ? FString() : FPath::Combine(FPath::GetDirectory(UserFile), "Colors.ini");
}

void MUIContext::SetDisplayScale(float InDisplayScale)
{
    ENGINE_CHECKF(InDisplayScale > 0.0f, "The display scale must be positive.");
    DisplayScale = InDisplayScale;
    ApplyStyle();
}

void MUIContext::Notify(EUINotify Type, FStringView Text, FUINotifyAction Action)
{
    if (Notifications.Num() >= MaxNotifications)
    {
        Notifications.RemoveAt(0);
    }
    FNotification Notification;
    Notification.Type = Type;
    Notification.Text = FString(Text);
    Notification.TimeLeft = Type == EUINotify::Error ? ErrorNotificationSeconds : NotificationSeconds;
    if (!Action.Label.IsEmpty())
    {
        Notification.TimeLeft = ActionNotificationSeconds;
    }
    Notification.Action = MoveTemp(Action);
    Notifications.Add(MoveTemp(Notification));
}

FUIFont MUIContext::FindOrAddFont(FStringView Key, const TFunction<TResult<TArray<uint8>>()>& Read)
{
    if (const FUIFont* const Found = FileFonts.Find(FString(Key)))
    {
        return *Found;
    }
    const TResult<TArray<uint8>> Data = Read();
    if (Data.IsError())
    {
        return {};
    }
    FUIFont Font;
    Font.Font = FUIFonts::AddFileFont(Data.GetValue());
    FileFonts.Add(FString(Key), Font);
    return Font;
}

void MUIContext::DrawOverlays()
{
    if (bPanelsVisible && Panels.HasOpenPanels())
    {
        DrawPanels();
    }
    SUIOverlays::DrawSaveLayoutDialog(*this);
    SaveSettingsWhenSettled();
    ExpireNotifications();
    if (!Notifications.IsEmpty())
    {
        SUIOverlays::DrawNotifications(*this);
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
    case EUIFont::Text:      return FUIFonts::TextLineHeight(Style.Metrics.TextSize) * GetZoom();
    case EUIFont::Strong:    return FUIFonts::TextLineHeight(Style.Metrics.TextSize) * GetZoom();
    case EUIFont::Mono:      return FUIFonts::MonoLineHeight(Style.Metrics.MonoSize) * GetZoom();
    case EUIFont::Title:     return FUIFonts::TextLineHeight(Style.Metrics.TitleSize) * GetZoom();
    case EUIFont::Section:   return FUIFonts::TextLineHeight(Style.Metrics.SectionSize) * GetZoom();
    case EUIFont::Small:     return FUIFonts::TextLineHeight(Style.Metrics.SmallSize) * GetZoom();
    case EUIFont::MonoSmall: return FUIFonts::MonoLineHeight(Style.Metrics.MonoSmallSize) * GetZoom();
    }
    return FUIFonts::TextLineHeight(Style.Metrics.TextSize) * GetZoom();
}

MUIContext* MUIContext::FindCurrent()
{
    return ImGui::GetCurrentContext() != nullptr ? static_cast<MUIContext*>(ImGui::GetIO().UserData) : nullptr;
}

MUIContext& MUIContext::GetCurrent()
{
    MUIContext* const Context = static_cast<MUIContext*>(ImGui::GetIO().UserData);
    ENGINE_CHECKF(Context != nullptr, "A UI widget was drawn without a UI context. The application creates it after the ImGui context.");
    return *Context;
}
