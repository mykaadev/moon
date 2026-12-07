#include "UI/Widgets/SUI.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Widgets/SUIDraw.h"

#include <imgui_internal.h>

bool SUI::IsCtrlDown()
{
    return ImGui::GetIO().KeyCtrl;
}

bool SUI::IsShiftDown()
{
    return ImGui::GetIO().KeyShift;
}

bool SUI::IsAltDown()
{
    return ImGui::GetIO().KeyAlt;
}

bool SUI::IsKeyDown(FStringView Key)
{
    const ImGuiKey Found = SUIDraw::FindKey(Key);
    return Found != ImGuiKey_None && ImGui::IsKeyDown(Found);
}

bool SUI::IsAnyItemActive()
{
    return ImGui::IsAnyItemActive();
}

bool SUI::WantsKeyboard()
{
    return ImGui::GetIO().WantCaptureKeyboard;
}

bool SUI::WantsMouse()
{
    return ImGui::GetIO().WantCaptureMouse;
}

void SUI::FocusNext()
{
    ImGui::SetKeyboardFocusHere();
}

void SUI::KeepLastVisible()
{
    ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
}

bool SUI::IsShortcutPressed(FStringView Shortcut, bool bWhileTyping)
{
    if (ImGui::GetIO().WantTextInput && !bWhileTyping)
    {
        return false;
    }

    // The modifiers must match exactly, so Ctrl Z is not Ctrl Shift Z
    bool bCtrl = false;
    bool bShift = false;
    bool bAlt = false;
    ImGuiKey Key = ImGuiKey_None;
    for (const FString& Word : FString(Shortcut).Split(" ", true))
    {
        if (Word == "Ctrl")
        {
            bCtrl = true;
        }
        else if (Word == "Shift")
        {
            bShift = true;
        }
        else if (Word == "Alt")
        {
            bAlt = true;
        }
        else
        {
            Key = SUIDraw::FindKey(Word);
        }
    }
    const ImGuiIO& IO = ImGui::GetIO();
    return Key != ImGuiKey_None && IO.KeyCtrl == bCtrl && IO.KeyShift == bShift && IO.KeyAlt == bAlt && ImGui::IsKeyPressed(Key, false);
}

void SUI::CopyToClipboard(FStringView Text)
{
    ImGui::SetClipboardText(FString(Text).GetCStr());
}

FString SUI::GetClipboard()
{
    const char* const Text = ImGui::GetClipboardText();
    return Text != nullptr ? FString(Text) : FString();
}

FString SUI::TakePressedShortcut()
{
    // The names that shortcuts use, as the key parser reads them
    TArray<FString> Names;
    for (char Letter = 'A'; Letter <= 'Z'; ++Letter)
    {
        Names.Add(FString(FStringView(&Letter, 1)));
    }
    for (char Digit = '0'; Digit <= '9'; ++Digit)
    {
        Names.Add(FString(FStringView(&Digit, 1)));
    }
    for (int32 Number = 1; Number <= 12; ++Number)
    {
        Names.Add(FString::Format("F{}", Number));
    }
    for (const FStringView Named : {"Del", "Esc", "Enter", "Space", "Tab", "Backspace", "Insert", "Home", "End", "PageUp", "PageDown", "Up", "Down", "Left", "Right"})
    {
        Names.Add(FString(Named));
    }
    const ImGuiIO& Input = ImGui::GetIO();
    for (const FString& Name : Names)
    {
        const ImGuiKey Key = SUIDraw::FindKey(Name);
        if (Key != ImGuiKey_None && ImGui::IsKeyPressed(Key, false))
        {
            return FString::Format("{}{}{}{}", Input.KeyCtrl ? "Ctrl " : "", Input.KeyShift ? "Shift " : "", Input.KeyAlt ? "Alt " : "", Name);
        }
    }
    return FString();
}

bool SUI::BeginDragSource(FStringView Type, FStringView Payload)
{
    if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
    {
        return false;
    }
    const FString TypeText(Type);
    ImGui::SetDragDropPayload(TypeText.GetCStr(), Payload.GetData(), Payload.Len(), ImGuiCond_Once);
    return true;
}

void SUI::EndDragSource()
{
    ImGui::EndDragDropSource();
}

TOptional<FString> SUI::GetDragged(FStringView Type)
{
    const ImGuiPayload* const Payload = ImGui::GetDragDropPayload();
    const FString TypeText(Type);
    if (Payload == nullptr || !Payload->IsDataType(TypeText.GetCStr()))
    {
        return {};
    }
    return FString(FStringView(static_cast<const char*>(Payload->Data), static_cast<int32>(Payload->DataSize)));
}
