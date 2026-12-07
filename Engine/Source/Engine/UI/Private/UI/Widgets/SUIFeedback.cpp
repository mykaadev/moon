#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUIDraw.h"

#include <imgui_internal.h>

void SUI::Tooltip(FStringView Text)
{
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(Scaled(320.0f));
        ImGui::TextUnformatted(FUIImGui::Begin(Text), FUIImGui::End(Text));
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

bool SUI::BeginTooltipPanel()
{
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        return false;
    }
    ImGui::BeginTooltip();
    return true;
}

void SUI::EndTooltipPanel()
{
    ImGui::EndTooltip();
}

void SUI::ProgressBar(float Fraction, FStringView Overlay)
{
    const FString Text(Overlay);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, FUIImGui::ToVec4(GetStyle().Colors.Accent));
    ImGui::ProgressBar(FMath::Clamp(Fraction, 0.0f, 1.0f), ImVec2(FUIImGui::FillWidth, 0.0f), Overlay.IsEmpty() ? nullptr : Text.GetCStr());
    ImGui::PopStyleColor();
}

void SUI::CommandLine(FStringView Command)
{
    TextInFont("Same as running", EUIFont::Small, EUITone::Faint);

    FUITextBuffer Buffer = SUIDraw::ToTextBuffer(Command);

    ImGui::PushID(FUIImGui::Begin(Command), FUIImGui::End(Command));
    const float CopyWidth = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
    {
        const SUIFontScope Scope(EUIFont::Mono);
        ImGui::PushStyleColor(ImGuiCol_Text, FUIImGui::ToVec4(GetStyle().Colors.TextCode));
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - CopyWidth);
        ImGui::InputText("##Command", Buffer.GetData(), static_cast<size_t>(Buffer.Num()), ImGuiInputTextFlags_ReadOnly);
        ImGui::PopStyleColor();
    }
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    if (IconButton(EUIIcon::Copy, "Copy the command"))
    {
        ImGui::SetClipboardText(Buffer.GetData());
        Notify(EUINotify::Success, "Copied the command.");
    }
    ImGui::PopID();
}

void SUI::Notify(EUINotify Kind, FStringView Text)
{
    MUIContext::Get().Notify(Kind, Text);
}

void SUI::OpenConfirm(FStringView Id)
{
    const FString Name(Id);
    ImGui::OpenPopup(Name.GetCStr());
}

EUIConfirm SUI::ConfirmDialog(FStringView Id, FStringView Title, FStringView Text, FStringView ConfirmLabel, EUIButton ConfirmKind)
{
    EUIConfirm Result = EUIConfirm::Waiting;
    if (BeginDialog(Id))
    {
        SUI::Title(Title);
        Space(4.0f);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + Scaled(DialogWidth));
        SUIDraw::ColoredText(Text, GetStyle().Colors.TextMuted);
        ImGui::PopTextWrapPos();
        Result = DialogButtons(ConfirmLabel, ConfirmKind);
        EndDialog();
    }
    return Result;
}

bool SUI::BeginDialog(FStringView Id)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(Viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(16.0f), Scaled(14.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(6.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(GetStyle().Colors.PopupLine));
    const FString Name(Id);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    const bool bOpen = ImGui::BeginPopupModal(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return bOpen;
}

void SUI::EndDialog()
{
    ImGui::EndPopup();
}

void SUI::CloseDialog()
{
    ImGui::CloseCurrentPopup();
}

EUIConfirm SUI::DialogButtons(FStringView ConfirmLabel, EUIButton ConfirmKind, bool bCanConfirm)
{
    // Enter takes the default: the confirm button, or Cancel when the confirm button destroys something
    const bool bEnter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
    const bool bConfirmIsDefault = ConfirmKind != EUIButton::Danger;
    Space(12.0f);
    const float Left = ImGui::GetCursorPosX();
    {
        const SUIFontScope Scope(EUIFont::Small);
        ImGui::AlignTextToFramePadding();
        SUIDraw::ColoredText("Enter = default \xC2\xB7 Esc = cancel", GetStyle().Colors.TextFaint);
    }
    const float ButtonsWidth = GetButtonWidth("Cancel") + GetButtonWidth(ConfirmLabel) + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SameLine(FMath::Max(Left + Scaled(DialogWidth) - ButtonsWidth, ImGui::GetCursorPosX()));

    // The confirm button first, then Cancel at the end of the row
    EUIConfirm Result = EUIConfirm::Waiting;
    {
        const SUIDisabledScope Disabled(!bCanConfirm);
        if (Button(ConfirmLabel, ConfirmKind) || (bEnter && bConfirmIsDefault && bCanConfirm))
        {
            Result = EUIConfirm::Confirmed;
        }
    }
    SameLine();
    if (Button("Cancel", EUIButton::Ghost) || ImGui::IsKeyPressed(ImGuiKey_Escape) || (bEnter && !bConfirmIsDefault))
    {
        Result = EUIConfirm::Cancelled;
    }
    if (Result != EUIConfirm::Waiting)
    {
        ImGui::CloseCurrentPopup();
    }
    return Result;
}
