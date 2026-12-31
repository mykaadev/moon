#include "UI/Libraries/LUIImGuiLibrary.h"

#include "UI/Libraries/LUIFontsLibrary.h"
#include "UI/Types/FUIDrop.h"

#include <imgui_internal.h>

ImGuiStyle LUIImGuiLibrary::ToStyle(const FUIStyle& Style, float Scale)
{
    ImGuiStyle Target;
    SetSizes(Style.Metrics, Target);
    SetColors(Style.Colors, Target);
    Target.ScaleAllSizes(Scale);
    Target.FontScaleDpi = Scale;
    return Target;
}

void LUIImGuiLibrary::SetSizes(const FUIMetrics& Metrics, ImGuiStyle& Target)
{
    Target.WindowPadding = ToVec2(Metrics.WindowPadding);
    Target.FramePadding = ToVec2(Metrics.FramePadding);
    Target.ItemSpacing = ToVec2(Metrics.ItemSpacing);
    Target.ItemInnerSpacing = ImVec2(4.0f, 4.0f);
    Target.CellPadding = ToVec2(Metrics.CellPadding);
    Target.IndentSpacing = 14.0f;
    Target.ScrollbarSize = Metrics.ScrollbarSize;
    Target.ScrollbarRounding = Metrics.ScrollbarSize * 0.5f;
    Target.GrabMinSize = 8.0f;
    Target.WindowRounding = 0.0f;
    Target.ChildRounding = Metrics.Rounding + 2.0f;
    Target.PopupRounding = Metrics.Rounding + 2.0f;
    Target.MenuItemRounding = Metrics.Rounding;
    Target.FrameRounding = Metrics.Rounding;
    Target.GrabRounding = Metrics.Rounding;
    Target.TabRounding = Metrics.Rounding + 2.0f;
    Target.WindowMenuButtonPosition = ImGuiDir_None;
    Target.WindowBorderSize = 1.0f;
    Target.ChildBorderSize = 1.0f;
    Target.PopupBorderSize = 1.0f;
    Target.FrameBorderSize = 1.0f;
    Target.TabBorderSize = 0.0f;
    Target.TabBarBorderSize = 1.0f;
    Target.TabBarOverlineSize = 0.0f;
    Target.DockingSeparatorSize = Metrics.PanelGap;
    Target.FontSizeBase = LUIFontsLibrary::TextLineHeight(Metrics.TextSize);
}

void LUIImGuiLibrary::SetColors(const FUIColors& Colors, ImGuiStyle& Target)
{
    // Selected rows show the accent at 22% opacity
    const FColor Selected = Colors.Accent.WithAlpha(56);
    ImVec4* const Slots = Target.Colors;
    Slots[ImGuiCol_Text] = ToVec4(Colors.Text);
    Slots[ImGuiCol_TextDisabled] = ToVec4(Colors.TextFaint);
    Slots[ImGuiCol_WindowBg] = ToVec4(Colors.Panel);
    Slots[ImGuiCol_ChildBg] = ToVec4(FColor::Transparent());
    Slots[ImGuiCol_PopupBg] = ToVec4(Colors.Raised);
    Slots[ImGuiCol_Border] = ToVec4(Colors.Line);
    Slots[ImGuiCol_BorderShadow] = ToVec4(FColor::Transparent());
    Slots[ImGuiCol_FrameBg] = ToVec4(Colors.Field);
    Slots[ImGuiCol_FrameBgHovered] = ToVec4(Colors.PanelHeader);
    Slots[ImGuiCol_FrameBgActive] = ToVec4(Colors.Field);
    Slots[ImGuiCol_TitleBg] = ToVec4(Colors.Chrome);
    Slots[ImGuiCol_TitleBgActive] = ToVec4(Colors.Chrome);
    Slots[ImGuiCol_TitleBgCollapsed] = ToVec4(Colors.Chrome);
    Slots[ImGuiCol_MenuBarBg] = ToVec4(Colors.Chrome);
    Slots[ImGuiCol_ScrollbarBg] = ToVec4(FColor::Transparent());
    Slots[ImGuiCol_ScrollbarGrab] = ToVec4(Colors.Line);
    Slots[ImGuiCol_ScrollbarGrabHovered] = ToVec4(Colors.ControlLine);
    Slots[ImGuiCol_ScrollbarGrabActive] = ToVec4(Colors.TextFaint);
    Slots[ImGuiCol_CheckMark] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_CheckboxSelectedBg] = ToVec4(Colors.Field);
    Slots[ImGuiCol_SliderGrab] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_SliderGrabActive] = ToVec4(FColor::Lerp(Colors.Accent, FColor::White(), 0.25f));
    Slots[ImGuiCol_Button] = ToVec4(Colors.Control);
    Slots[ImGuiCol_ButtonHovered] = ToVec4(FColor::Lerp(Colors.Control, FColor::White(), 0.06f));
    Slots[ImGuiCol_ButtonActive] = ToVec4(Colors.ControlActive);
    Slots[ImGuiCol_Header] = ToVec4(Selected);
    Slots[ImGuiCol_HeaderHovered] = ToVec4(Colors.Hover);
    Slots[ImGuiCol_HeaderActive] = ToVec4(Colors.Accent.WithAlpha(77));

    // Panels stand apart by a gap that shows what is behind them; the lines of menus have a color of their own
    Slots[ImGuiCol_Separator] = ToVec4(Colors.Chrome);
    Slots[ImGuiCol_SeparatorHovered] = ToVec4(Colors.Accent.WithAlpha(150));
    Slots[ImGuiCol_SeparatorActive] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_ResizeGrip] = ToVec4(FColor::Transparent());
    Slots[ImGuiCol_ResizeGripHovered] = ToVec4(Colors.Accent.WithAlpha(100));
    Slots[ImGuiCol_ResizeGripActive] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_InputTextCursor] = ToVec4(Colors.Text);
    Slots[ImGuiCol_Tab] = ToVec4(FColor::Transparent());
    Slots[ImGuiCol_TabHovered] = ToVec4(Colors.Hover);
    Slots[ImGuiCol_TabSelected] = ToVec4(Colors.Panel);
    Slots[ImGuiCol_TabSelectedOverline] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_TabDimmed] = ToVec4(FColor::Transparent());
    Slots[ImGuiCol_TabDimmedSelected] = ToVec4(Colors.Panel);
    Slots[ImGuiCol_TabDimmedSelectedOverline] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_DockingPreview] = ToVec4(Colors.Accent.WithAlpha(120));
    Slots[ImGuiCol_DockingEmptyBg] = ToVec4(Colors.Base);
    Slots[ImGuiCol_PlotLines] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_PlotLinesHovered] = ToVec4(Colors.Warning);
    Slots[ImGuiCol_PlotHistogram] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_PlotHistogramHovered] = ToVec4(Colors.Warning);
    Slots[ImGuiCol_TableHeaderBg] = ToVec4(Colors.PanelHeader);
    Slots[ImGuiCol_TableBorderStrong] = ToVec4(Colors.Line);
    Slots[ImGuiCol_TableBorderLight] = ToVec4(Colors.LineSoft);
    Slots[ImGuiCol_TableRowBg] = ToVec4(Colors.Panel);
    Slots[ImGuiCol_TableRowBgAlt] = ToVec4(Colors.RowAlt);
    Slots[ImGuiCol_TextLink] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_TextSelectedBg] = ToVec4(Colors.Accent.WithAlpha(90));
    Slots[ImGuiCol_TreeLines] = ToVec4(Colors.Line);
    Slots[ImGuiCol_DragDropTarget] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_DragDropTargetBg] = ToVec4(Colors.Accent.WithAlpha(40));
    Slots[ImGuiCol_UnsavedMarker] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_NavCursor] = ToVec4(Colors.Accent);
    Slots[ImGuiCol_NavWindowingHighlight] = ToVec4(Colors.Accent.WithAlpha(180));
    Slots[ImGuiCol_NavWindowingDimBg] = ToVec4(FColor::Black().WithAlpha(120));
    Slots[ImGuiCol_ModalWindowDimBg] = ToVec4(FColor::Black().WithAlpha(140));
}

bool LUIImGuiLibrary::TextField(const FString& Label, FStringView Hint, FString& Text, ImGuiInputTextFlags Flags,
    const TFunction<void(ImGuiInputTextCallbackData&)>& OnEvent)
{
    return EditText(Text, OnEvent, [&Label, Hint, Flags](char* Letters, int32 Count, ImGuiInputTextCallback Callback, void* Data)
    {
        return ImGui::InputTextWithHint(Label.GetCStr(), FString(Hint).GetCStr(), Letters, static_cast<size_t>(Count),
            Flags | ImGuiInputTextFlags_CallbackResize, Callback, Data);
    });
}

bool LUIImGuiLibrary::TextArea(const FString& Label, FStringView Hint, FString& Text, ImVec2 Size, ImGuiInputTextFlags Flags)
{
    return EditText(Text, {}, [&Label, Hint, Size, Flags](char* Letters, int32 Count, ImGuiInputTextCallback Callback, void* Data)
    {
        return ImGui::InputTextEx(Label.GetCStr(), FString(Hint).GetCStr(), Letters, Count, Size,
            Flags | ImGuiInputTextFlags_Multiline | ImGuiInputTextFlags_WordWrap | ImGuiInputTextFlags_CallbackResize, Callback, Data);
    });
}

int32 LUIImGuiLibrary::CountLines(FStringView Text, float Width)
{
    int32 Lines = 1;
    for (const char* Place = Begin(Text); Place < End(Text);)
    {
        Place = ImFontCalcWordWrapPositionEx(
            ImGui::GetFont(), ImGui::GetFontSize(), Place, End(Text), LMathLibrary::Max(Width, 1.0f), ImDrawTextFlags_WrapKeepBlanks);
        if (Place < End(Text))
        {
            ++Lines;
            Place += *Place == '\n' ? 1 : 0;
        }
    }
    return Lines;
}

bool LUIImGuiLibrary::EditText(FString& Text, const TFunction<void(ImGuiInputTextCallbackData&)>& OnEvent, const FDrawField& DrawField)
{
    struct FEdit
    {
        const TFunction<void(ImGuiInputTextCallbackData&)>& OnEvent;
        TArray<char> Letters = {};
        bool bWritten = false;
    };
    FEdit Edit = FEdit(OnEvent);
    Edit.Letters.Append(Text.GetCStr(), Text.Len() + 1);

    // ImGui asks for room right before it writes a changed text
    const ImGuiInputTextCallback HandleEvent = [](ImGuiInputTextCallbackData* Data) -> int
    {
        FEdit& Edited = *static_cast<FEdit*>(Data->UserData);
        if (Data->EventFlag != ImGuiInputTextFlags_CallbackResize)
        {
            Edited.OnEvent(*Data);
            return 0;
        }
        Edited.Letters.SetNum(Data->BufSize);
        Data->Buf = Edited.Letters.GetData();
        Edited.bWritten = true;
        return 0;
    };
    const bool bResult = DrawField(Edit.Letters.GetData(), Edit.Letters.Num(), HandleEvent, &Edit);
    if (Edit.bWritten)
    {
        Text = FString(Edit.Letters.GetData());
    }
    return bResult;
}

bool LUIImGuiLibrary::IsRowNeeded(float Top, float Bottom, const ImRect& Clip)
{
    if (Top <= Clip.Max.y && Bottom >= Clip.Min.y)
    {
        return true;
    }

    // The keyboard only finds drawn rows: the one it is on, those beside it, those up to a page away, and any with Tab.
    // A button that is held is where the keyboard is
    const ImGuiContext& Context = *ImGui::GetCurrentContext();
    ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    if (Context.NavWindow != Window)
    {
        return false;
    }
    ImRect Keys = ImGui::WindowRectRelToAbs(Window, Window->NavRectRel[ImGuiNavLayer_Main]);
    Keys.Add(Context.NavScoringRect);
    Keys.Add(Context.NavScoringNoClipRect);
    const float Height = Bottom - Top;
    return (Context.NavMoveFlags & ImGuiNavMoveFlags_IsTabbing) != 0 || (Top <= Keys.Max.y + Height && Bottom >= Keys.Min.y - Height);
}

FUIDrop LUIImGuiLibrary::TakeDrop(FStringView Type, bool bHide)
{
    FUIDrop Drop;
    const FString TypeText(Type);
    const ImGuiDragDropFlags Flags = ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect
        | (bHide ? ImGuiDragDropFlags_AcceptNoPreviewTooltip : 0);
    if (const ImGuiPayload* const Payload = ImGui::AcceptDragDropPayload(TypeText.GetCStr(), Flags))
    {
        Drop.bOver = true;
        Drop.bDropped = Payload->IsDelivery();
        Drop.Payload = FString(FStringView(static_cast<const char*>(Payload->Data), static_cast<int32>(Payload->DataSize)));
    }
    ImGui::EndDragDropTarget();
    return Drop;
}
