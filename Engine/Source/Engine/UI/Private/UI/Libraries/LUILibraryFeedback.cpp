#include "UI/Libraries/LUILibrary.h"

#include "UI/Libraries/LUIDrawLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Objects/MUIWidgetRecorder.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "UI/Widgets/WUIWindowBarWidget.h"

#include <imgui_internal.h>

// The shortest bar of a task progress row, in pixels before scaling
static constexpr float TaskBarMinWidth = 120.0f;

void LUILibrary::Tooltip(FStringView Text)
{
    // A widget without a label of its own, such as an icon button, takes the tooltip as its id
    if (MUIWidgetRecorder* const Recorder = FindRecording())
    {
        Recorder->NameLastWidget(Text);
    }
    if (!Text.IsEmpty() && BeginTooltipPanel())
    {
        DrawTooltipText(Text);
        EndTooltipPanel();
    }
}

void LUILibrary::MouseText(FStringView Text)
{
    OpenTooltip();
    DrawTooltipText(Text);
    EndTooltipPanel();
}

void LUILibrary::DrawTooltipText(FStringView Text)
{
    // The first line names what it does; the lines after it explain, quieter
    const int32 Break = Text.Find("\n");
    const FStringView Title = Break == IndexNone ? Text : Text.Left(Break);
    const FStringView Rest = Break == IndexNone ? FStringView() : Text.Mid(Break + 1);
    ImGui::PushTextWrapPos(Scaled(320.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(GetStyle().Colors.Text));
    ImGui::TextUnformatted(LUIImGuiLibrary::Begin(Title), LUIImGuiLibrary::End(Title));
    ImGui::PopStyleColor();
    if (!Rest.IsEmpty())
    {
        ImGui::Dummy(ImVec2(0.0f, Scaled(2.0f)));
        const MUIFontScope Font(EUIFont::Small);
        ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(GetStyle().Colors.TextMuted));
        ImGui::TextUnformatted(LUIImGuiLibrary::Begin(Rest), LUIImGuiLibrary::End(Rest));
        ImGui::PopStyleColor();
    }
    ImGui::PopTextWrapPos();
}

bool LUILibrary::BeginTooltipPanel()
{
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled))
    {
        return false;
    }
    OpenTooltip();
    return true;
}

void LUILibrary::OpenTooltip()
{
    // The same size over a widget that is zoomed
    PushZoom(1.0f);
    // One look for every tooltip: room around the text and the popup's line
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(9.0f), Scaled(7.0f)));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(GetStyle().Colors.PopupLine));
    ImGui::BeginTooltip();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

void LUILibrary::EndTooltipPanel()
{
    PopZoom();
    ImGui::EndTooltip();
}

void LUILibrary::ProgressBar(float Fraction, FStringView Overlay)
{
    const FString Text(Overlay);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, LUIImGuiLibrary::ToVec4(GetStyle().Colors.Accent));
    ImGui::ProgressBar(LMathLibrary::Clamp(Fraction, 0.0f, 1.0f), ImVec2(LUIImGuiLibrary::FillWidth, 0.0f), Overlay.IsEmpty() ? nullptr : Text.GetCStr());
    ImGui::PopStyleColor();
}

EUITaskClick LUILibrary::TaskProgress(FStringView Id, FStringView Text, int32 Done, int32 Total, bool bCanCancel, float Width)
{
    // Measured first, so the bar takes what the parts leave of Width
    const FUIColors& Colors = GetStyle().Colors;
    const MUIFontScope Font(EUIFont::Small);
    const FString Steps = Total > 0 ? FString::Format("{} / {}", Done, Total) : FString();
    const float Gap = Scaled(10.0f);
    const float DotEnd = Scaled(8.0f + 7.0f + 6.0f);
    const float TextWidth = MeasureText(Text, EUIFont::Small);
    const float StepsWidth = Steps.IsEmpty() ? 0.0f : MeasureText(Steps, EUIFont::MonoSmall) + Gap;
    const float CancelWidth = bCanCancel ? MeasureText("Cancel", EUIFont::Small) + Scaled(12.0f) : 0.0f;
    const float Parts = DotEnd + TextWidth + Gap + StepsWidth + Gap + CancelWidth + Scaled(4.0f);
    const float BarWidth = LMathLibrary::Max(Scaled(TaskBarMinWidth), Width - Parts);
    const WUICanvasWidget Canvas(Id, FVector2(Parts + BarWidth, GetLineHeight(EUIFont::Small) + Scaled(4.0f)));
    const FVector2 Size = Canvas.GetSize();
    const float TextY = (Size.Y - GetLineHeight(EUIFont::Small)) * 0.5f;
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Canvas.IsHovered() ? Colors.Hover : Colors.Raised, Scaled(3.0f));
    Canvas.StrokeRect(FVector2(0.0f, 0.0f), Size, Colors.PopupLine, 1.0f, Scaled(3.0f));

    // A dot, the text and the steps in mono
    Canvas.FillCircle(FVector2(Scaled(11.5f), Size.Y * 0.5f), Scaled(3.5f), Colors.Accent);
    float X = DotEnd;
    Canvas.Text(FVector2(X, TextY), Text, Colors.Text);
    X += TextWidth + Gap;
    if (!Steps.IsEmpty())
    {
        const MUIFontScope Mono(EUIFont::MonoSmall);
        Canvas.Text(FVector2(X, (Size.Y - GetLineHeight(EUIFont::MonoSmall)) * 0.5f), Steps, Colors.TextFaint);
        X += StepsWidth;
    }

    // The bar: 4 pixels of accent on its track
    const float BarY = (Size.Y - Scaled(4.0f)) * 0.5f;
    Canvas.FillRect(FVector2(X, BarY), FVector2(X + BarWidth, BarY + Scaled(4.0f)), Colors.Line, Scaled(2.0f));
    const float Fraction = Total > 0 ? LMathLibrary::Clamp(static_cast<float>(Done) / static_cast<float>(Total), 0.0f, 1.0f) : 0.0f;
    if (Fraction > 0.0f)
    {
        Canvas.FillRect(FVector2(X, BarY), FVector2(X + BarWidth * Fraction, BarY + Scaled(4.0f)), Colors.Accent, Scaled(2.0f));
    }
    X += BarWidth + Gap;

    // Cancel at the end, lit while the mouse is over it
    bool bOverCancel = false;
    if (bCanCancel)
    {
        bOverCancel = Canvas.IsHovered() && Canvas.GetMousePosition().X >= X;
        if (bOverCancel)
        {
            Canvas.FillRect(FVector2(X, Scaled(2.0f)), FVector2(X + CancelWidth, Size.Y - Scaled(2.0f)),
                Colors.ControlActive, Scaled(3.0f));
        }
        Canvas.Text(FVector2(X + Scaled(6.0f), TextY), "Cancel", bOverCancel ? Colors.Text : Colors.TextMuted);
    }
    if (!Canvas.WasClicked())
    {
        return EUITaskClick::None;
    }
    return bOverCancel ? EUITaskClick::Cancel : EUITaskClick::Row;
}

void LUILibrary::CommandLine(FStringView Command)
{
    TextInFont("Same as running", EUIFont::Small, EUITone::Faint);

    ImGui::PushID(LUIImGuiLibrary::Begin(Command), LUIImGuiLibrary::End(Command));
    const float CopyWidth = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
    {
        const MUIFontScope Scope(EUIFont::Mono);
        ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(GetStyle().Colors.TextCode));
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - CopyWidth);
        FString Shown(Command);
        LUIImGuiLibrary::TextField("##Command", "", Shown, ImGuiInputTextFlags_ReadOnly);
        ImGui::PopStyleColor();
    }
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    if (IconButton(EUIIcon::Copy, "Copy the command"))
    {
        CopyToClipboard(Command);
        Notify(EUINotify::Success, "Copied the command.");
    }
    ImGui::PopID();
}

void LUILibrary::Notify(EUINotify Type, FStringView Text)
{
    MUIContext::GetCurrent().Notify(Type, Text);
}

void LUILibrary::OpenConfirm(FStringView Id)
{
    ImGui::OpenPopup(GetDialogName(Id, "").GetCStr());
}

FString LUILibrary::GetDialogName(FStringView Id, FStringView Title)
{
    // The part after ### is the identity, so the title may change
    return FString::Format("{}###{}", Title, Id);
}

EUIConfirm LUILibrary::ConfirmDialog(FStringView Id, FStringView Title, FStringView Text, FStringView ConfirmLabel, EUIButton ConfirmType)
{
    EUIConfirm Result = EUIConfirm::Waiting;
    if (BeginDialog(Id, Title))
    {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + GetDialogWidth());
        LUIDrawLibrary::ColoredText(Text, GetStyle().Colors.TextMuted);
        ImGui::PopTextWrapPos();
        Result = DialogButtons(ConfirmLabel, ConfirmType);
        if (Result != EUIConfirm::Waiting)
        {
            CloseDialog();
        }
        EndDialog();
    }
    return Result;
}

bool LUILibrary::BeginDialog(FStringView Id, FStringView Title)
{
    MUIContext& Context = MUIContext::GetCurrent();
    const FString Name = GetDialogName(Id, Title);
    const ImGuiID WindowId = ImHashStr(Name.GetCStr());
    const FUIWindowState* const Found = Context.WindowStates.Find(WindowId);
    const EUIWindowSize Size = Found != nullptr ? Found->Size : EUIWindowSize::Normal;
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGuiWindowFlags Flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    if (Size == EUIWindowSize::Minimized)
    {
        // ImGui does not roll up a dialog, so it gets the height of its title bar
        ImGui::SetNextWindowSize(ImVec2(Found->Extent.X, ImGui::GetFrameHeight()), ImGuiCond_Always);
        Flags |= ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    }
    else if (Found != nullptr)
    {
        Flags |= WUIWindowBarWidget::PlaceNext(Context, WindowId);
    }
    else
    {
        ImGui::SetNextWindowPos(Viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    }
    Flags |= Size == EUIWindowSize::Normal ? ImGuiWindowFlags_AlwaysAutoResize : ImGuiWindowFlags_None;
    const ImVec2 Padding(Scaled(16.0f), Scaled(14.0f));
    if (Size == EUIWindowSize::Normal)
    {
        // Words wrap at the width that the dialog gets from its first frame on, which also finds its middle
        ImGui::SetNextWindowSizeConstraints(ImVec2(Scaled(DialogWidth) + Padding.x * 2.0f, 0.0f), ImVec2(FLT_MAX, FLT_MAX));
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, Padding);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(6.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(GetStyle().Colors.PopupLine));
    const bool bOpen = ImGui::BeginPopupModal(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (!bOpen)
    {
        Context.WindowStates.Remove(WindowId);
        return false;
    }
    Context.bDialogClosed = WUIWindowBarWidget::Draw(Context, true);

    // No shortcut runs a command behind it, and no key answers what cannot be read
    HoldShortcuts();
    if (Size == EUIWindowSize::Minimized)
    {
        ImGui::GetIO().ClearInputKeys();
    }
    return true;
}

bool LUILibrary::WasDialogClosed()
{
    return MUIContext::GetCurrent().bDialogClosed;
}

float LUILibrary::GetDialogWidth()
{
    const FUIWindowState* const State = MUIContext::GetCurrent().WindowStates.Find(ImGui::GetCurrentWindow()->RootWindow->ID);
    const bool bFills = State != nullptr && State->Size == EUIWindowSize::Maximized;
    return bFills ? ImGui::GetContentRegionAvail().x : Scaled(DialogWidth);
}

bool LUILibrary::BeginTopDialog(FStringView Id)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    return BeginTopDialog(Id, FVector2(Viewport->GetCenter().x, Viewport->Pos.y + Scaled(40.0f)), FVector2(0.5f, 0.0f));
}

bool LUILibrary::BeginTopDialog(FStringView Id, FVector2 At, FVector2 Pivot)
{
    ImGui::SetNextWindowPos(ImVec2(At.X, At.Y), ImGuiCond_Always, ImVec2(Pivot.X, Pivot.Y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, Scaled(4.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, Scaled(6.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(GetStyle().Colors.PopupLine));
    const FString Name = GetDialogName(Id, "");
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking;
    const bool bOpen = ImGui::BeginPopupModal(Name.GetCStr(), nullptr, Flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    if (!bOpen)
    {
        return false;
    }
    HoldShortcuts();
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsWindowAppearing()
        && !ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows))
    {
        ImGui::CloseCurrentPopup();
    }
    return true;
}

void LUILibrary::EndDialog()
{
    ImGui::EndPopup();
}

void LUILibrary::CloseDialog()
{
    // The key that answered is spent, or Enter would also open what is selected behind the dialog
    ImGui::CloseCurrentPopup();
    ImGui::GetIO().ClearInputKeys();
}

EUIConfirm LUILibrary::DialogButtons(FStringView ConfirmLabel, EUIButton ConfirmType, bool bCanConfirm, bool bTakeKeys)
{
    // Enter takes the default: the confirm button, or Cancel if confirm destroys
    const bool bEnter = bTakeKeys && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter));
    const bool bEscape = bTakeKeys && ImGui::IsKeyPressed(ImGuiKey_Escape);
    const bool bConfirmIsDefault = ConfirmType != EUIButton::Danger;
    Space(12.0f);
    const float Left = ImGui::GetCursorPosX();
    const float Width = GetDialogWidth();
    {
        const MUIFontScope Scope(EUIFont::Small);
        ImGui::AlignTextToFramePadding();
        LUIDrawLibrary::ColoredText("Enter = default · Esc = cancel", GetStyle().Colors.TextFaint);
    }
    const float ButtonsWidth = GetButtonWidth("Cancel") + GetButtonWidth(ConfirmLabel) + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SameLine(LMathLibrary::Max(Left + Width - ButtonsWidth, ImGui::GetCursorPosX()));

    // The confirm button first, then Cancel at the end of the row
    EUIConfirm Result = EUIConfirm::Waiting;
    {
        const MUIDisabledScope Disabled(!bCanConfirm);
        if (Button(ConfirmLabel, ConfirmType) || (bEnter && bConfirmIsDefault && bCanConfirm))
        {
            Result = EUIConfirm::Confirmed;
        }
    }
    SameLine();
    if (Button("Cancel", EUIButton::Ghost) || bEscape || WasDialogClosed() || (bEnter && !bConfirmIsDefault))
    {
        Result = EUIConfirm::Cancelled;
    }
    return Result;
}
