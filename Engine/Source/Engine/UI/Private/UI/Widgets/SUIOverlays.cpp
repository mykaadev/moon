#include "UI/Widgets/SUIOverlays.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

#include <imgui.h>

void SUIOverlays::DrawSaveLayoutDialog(MUIContext& Context)
{
    static constexpr const char* DialogName = "Save Layout as";
    if (Context.bSaveLayoutDialogRequested)
    {
        ImGui::OpenPopup(DialogName);
        Context.bSaveLayoutDialogRequested = false;
        Context.bSaveLayoutDialogOpen = true;
    }
    if (!Context.bSaveLayoutDialogOpen)
    {
        return;
    }
    if (!SUI::BeginDialog(DialogName))
    {
        Context.bSaveLayoutDialogOpen = false;
        return;
    }
    const EUIConfirm Choice = DrawSaveLayoutForm(Context);
    if (Choice == EUIConfirm::Cancelled || (Choice == EUIConfirm::Confirmed && Context.SaveTypedLayout()))
    {
        Context.bSaveLayoutDialogOpen = false;
        SUI::CloseDialog();
    }
    SUI::EndDialog();
}


EUIConfirm SUIOverlays::DrawSaveLayoutForm(MUIContext& Context)
{
    // A compact dialog: the title, the name (red with the reason when it cannot be saved), and the keys and buttons
    SUI::Heading("Save Layout as");
    if (ImGui::IsWindowAppearing())
    {
        ImGui::SetKeyboardFocusHere();
        Context.SaveLayoutError.Clear();
    }
    SUI::SetNextWidth(SUI::Scaled(SUI::DialogWidth * 0.75f));
    if (SUI::TextField("LayoutName", Context.SaveLayoutName, "Name", EUIFont::Text, Context.SaveLayoutError.IsEmpty() ? EUITone::Normal : EUITone::Error))
    {
        Context.SaveLayoutError.Clear();
    }
    if (!Context.SaveLayoutError.IsEmpty())
    {
        SUI::TextInFont(Context.SaveLayoutError, EUIFont::Small, EUITone::Error);
    }
    return SUI::DialogButtons("Save", EUIButton::Primary, true);
}


void SUIOverlays::DrawNotifications(const MUIContext& Context)
{
    // One card per notification, newest at the bottom, in the bottom-right corner
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const float Scale = Context.GetScale();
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
        const float WrapWidth = MUIContext::NotificationWrapWidth * Scale;
        float TextWidth = 0.0f;
        for (const MUIContext::FNotification& Notification : Context.Notifications)
        {
            TextWidth = FMath::Max(TextWidth, ImGui::CalcTextSize(Notification.Text.GetCStr(), nullptr, false, WrapWidth).x);
        }
        for (const MUIContext::FNotification& Notification : Context.Notifications)
        {
            DrawNotificationCard(Context, Notification, TextWidth);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
}


void SUIOverlays::DrawNotificationCard(const MUIContext& Context, const MUIContext::FNotification& Notification, float TextWidth)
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
    const FColor Dot = FUIStyles::GetToneColor(Style, FUIStyles::GetNotifyTone(Notification.Type));
    ImDrawList* const DrawList = ImGui::GetWindowDrawList();
    DrawList->AddRectFilled(Min, Max, FUIImGui::ToU32(Style.Colors.Raised), Rounding);
    DrawList->AddRect(Min, Max, FUIImGui::ToU32(Border), Rounding);
    DrawList->AddCircleFilled(ImVec2(Min.x + Padding.x + DotSize * 0.5f, LineMiddle), DotSize * 0.5f, FUIImGui::ToU32(Dot));
    DrawList->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(Min.x + Padding.x + DotSize + DotGap, Min.y + Padding.y), FUIImGui::ToU32(Style.Colors.Text), Notification.Text.GetCStr(),
        nullptr, WrapWidth);
    ImGui::Dummy(ImVec2(Max.x - Min.x, Max.y - Min.y));
}
