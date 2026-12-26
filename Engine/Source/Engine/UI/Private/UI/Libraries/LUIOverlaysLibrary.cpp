#include "UI/Libraries/LUIOverlaysLibrary.h"

#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIContext.h"

#include <imgui.h>

void LUIOverlaysLibrary::DrawSaveLayoutDialog(MUIContext& Context)
{
    static constexpr const char* DialogName = "Save Layout as";
    if (Context.bSaveLayoutDialogRequested)
    {
        LUILibrary::OpenConfirm(DialogName);
        Context.bSaveLayoutDialogRequested = false;
        Context.bSaveLayoutDialogOpen = true;
    }
    if (!Context.bSaveLayoutDialogOpen)
    {
        return;
    }
    if (!LUILibrary::BeginDialog(DialogName, "Save Layout As"))
    {
        Context.bSaveLayoutDialogOpen = false;
        return;
    }
    const EUIConfirm Choice = DrawSaveLayoutForm(Context);
    if (Choice == EUIConfirm::Cancelled || (Choice == EUIConfirm::Confirmed && Context.SaveTypedLayout()))
    {
        Context.bSaveLayoutDialogOpen = false;
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();
}


EUIConfirm LUIOverlaysLibrary::DrawSaveLayoutForm(MUIContext& Context)
{
    // A compact dialog: the name, then the keys and buttons
    if (ImGui::IsWindowAppearing())
    {
        ImGui::SetKeyboardFocusHere();
        Context.SaveLayoutError.Clear();
    }
    LUILibrary::SetNextWidth(LUILibrary::GetDialogWidth());
    if (LUILibrary::TextField("LayoutName", Context.SaveLayoutName, "Name", EUIFont::Text, Context.SaveLayoutError.IsEmpty() ? EUITone::Normal : EUITone::Error))
    {
        Context.SaveLayoutError.Clear();
    }
    if (!Context.SaveLayoutError.IsEmpty())
    {
        LUILibrary::TextInFont(Context.SaveLayoutError, EUIFont::Small, EUITone::Error);
    }
    return LUILibrary::DialogButtons("Save", EUIButton::Primary, true);
}


void LUIOverlaysLibrary::DrawNotifications(MUIContext& Context)
{
    // One card per notification, newest at the bottom, in the bottom-right corner
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const float Scale = Context.GetScale();
    const float Margin = 12.0f * Scale;
    ImGui::SetNextWindowPos(ImVec2(Viewport->WorkPos.x + Viewport->WorkSize.x - Margin, Viewport->WorkPos.y + Viewport->WorkSize.y - Margin), ImGuiCond_Always, ImVec2(1.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, LUIImGuiLibrary::ToVec4(FColor::Transparent()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 6.0f * Scale));
    ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings
        | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking;

    // The mouse goes through the cards to what is under them, unless one has a button
    const bool bAnyAction = Context.Notifications.ContainsByPredicate([](const MUIContext::FNotification& Notification)
    {
        return !Notification.Action.Label.IsEmpty();
    });
    if (!bAnyAction)
    {
        Flags |= ImGuiWindowFlags_NoInputs;
    }
    TFunction<void()> Clicked;
    if (ImGui::Begin("##Notifications", nullptr, Flags))
    {
        // The cards share the width of the longest message
        const float WrapWidth = MUIContext::NotificationWrapWidth * Scale;
        float TextWidth = 0.0f;
        for (const MUIContext::FNotification& Notification : Context.Notifications)
        {
            const float Width = ImGui::CalcTextSize(Notification.Text.GetCStr(), nullptr, false, WrapWidth).x;
            TextWidth = LMathLibrary::Max(TextWidth, Width + GetActionWidth(Context, Notification));
        }
        for (MUIContext::FNotification& Notification : Context.Notifications)
        {
            if (DrawNotificationCard(Context, Notification, TextWidth))
            {
                Clicked = MoveTemp(Notification.Action.Run);
                Notification.TimeLeft = 0.0f;
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();

    // Last, as it may show another notice
    if (Clicked)
    {
        Clicked();
    }
}

float LUIOverlaysLibrary::GetActionWidth(const MUIContext& Context, const MUIContext::FNotification& Notification)
{
    return Notification.Action.Label.IsEmpty() ? 0.0f : LUILibrary::GetButtonWidth(Notification.Action.Label) + 10.0f * Context.GetScale();
}

bool LUIOverlaysLibrary::DrawNotificationCard(const MUIContext& Context, MUIContext::FNotification& Notification, float TextWidth)
{
    const FUIStyle& Style = Context.GetStyle();
    const float Scale = Context.GetScale();
    const float WrapWidth = MUIContext::NotificationWrapWidth * Scale;
    const ImVec2 Padding(9.0f * Scale, 7.0f * Scale);
    const float DotSize = 7.0f * Scale;
    const float DotGap = 6.0f * Scale;
    const float Rounding = 4.0f * Scale;
    const ImVec2 TextSize = ImGui::CalcTextSize(Notification.Text.GetCStr(), nullptr, false, WrapWidth);
    const ImVec2 Min = ImGui::GetCursorScreenPos();
    const ImVec2 Max(Min.x + Padding.x * 2.0f + DotSize + DotGap + TextWidth, Min.y + TextSize.y + Padding.y * 2.0f);
    const float LineMiddle = Min.y + Padding.y + ImGui::GetTextLineHeight() * 0.5f;
    const FColor Border = Notification.Type == EUINotify::Error ? Style.Colors.DangerLine : Style.Colors.PopupLine;
    const FColor Dot = LUIStylesLibrary::GetToneColor(Style, LUIStylesLibrary::GetNotifyTone(Notification.Type));
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, LUIImGuiLibrary::ToU32(Style.Colors.Raised), Rounding);
    DrawList->AddRect(Min, Max, LUIImGuiLibrary::ToU32(Border), Rounding);
    DrawList->AddCircleFilled(ImVec2(Min.x + Padding.x + DotSize * 0.5f, LineMiddle), DotSize * 0.5f, LUIImGuiLibrary::ToU32(Dot));
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(Min.x + Padding.x + DotSize + DotGap, Min.y + Padding.y), LUIImGuiLibrary::ToU32(Style.Colors.Text), Notification.Text.GetCStr(),
        nullptr, WrapWidth);
    bool bClicked = false;
    if (!Notification.Action.Label.IsEmpty())
    {
        // The button at the right edge, and the notice waits while the mouse is on it
        const float Width = LUILibrary::GetButtonWidth(Notification.Action.Label);
        const float Height = LUILibrary::GetFieldHeight();
        ImGui::SetCursorScreenPos(ImVec2(Max.x - Padding.x - Width, (Min.y + Max.y - Height) * 0.5f));
        bClicked = LUILibrary::Button(FString::Format("{}##{}", Notification.Action.Label, Notification.Text), EUIButton::Primary);
        LUILibrary::Tooltip(FString::Format("{}\nDoes what the button says, then closes this notice.", Notification.Action.Label));
        if (ImGui::IsMouseHoveringRect(Min, Max))
        {
            Notification.TimeLeft = LMathLibrary::Max(Notification.TimeLeft, MUIContext::NotificationSeconds);
        }
        ImGui::SetCursorScreenPos(Min);
    }
    ImGui::Dummy(ImVec2(Max.x - Min.x, Max.y - Min.y));
    return bClicked;
}
