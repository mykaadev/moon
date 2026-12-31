#include "UI/Libraries/LUILibrary.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "UI/Libraries/LUIDrawLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Objects/MUIContext.h"

#include <imgui_internal.h>

bool LUILibrary::IsCtrlDown()
{
    return ImGui::GetIO().KeyCtrl;
}

bool LUILibrary::IsShiftDown()
{
    return ImGui::GetIO().KeyShift;
}

bool LUILibrary::IsAltDown()
{
    return ImGui::GetIO().KeyAlt;
}

bool LUILibrary::IsKeyDown(FStringView Key)
{
    const ImGuiKey Found = static_cast<ImGuiKey>(FindKey(Key));
    return Found != ImGuiKey_None && ImGui::IsKeyDown(Found);
}

bool LUILibrary::IsAnyItemActive()
{
    return ImGui::IsAnyItemActive();
}

bool LUILibrary::IsFieldChanging()
{
    const ImGuiContext& Context = *ImGui::GetCurrentContext();
    return Context.ActiveId != 0 && Context.ActiveIdHasBeenEditedBefore;
}

bool LUILibrary::IsPanelPressed()
{
    bool bPressed = MUIContext::GetCurrent().bPressWaits || ImGui::IsAnyMouseDown();
    for (int32 Button = 0; Button < ImGuiMouseButton_COUNT && !bPressed; ++Button)
    {
        bPressed = ImGui::IsMouseReleased(Button);
    }
    return bPressed && ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
}

bool LUILibrary::WantsKeyboard()
{
    return ImGui::GetIO().WantCaptureKeyboard;
}

bool LUILibrary::IsPanelFocused()
{
    return ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
}

bool LUILibrary::IsRegionFocused()
{
    return ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows);
}

void LUILibrary::FocusNext()
{
    ImGui::SetKeyboardFocusHere();
}

void LUILibrary::KeepLastVisible()
{
    ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
}

void LUILibrary::RevealLast()
{
    ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleCenterY);
}

bool LUILibrary::IsShortcutPressed(FStringView Shortcut, bool bWhileTyping)
{
    if (ImGui::GetIO().WantTextInput && !bWhileTyping)
    {
        return false;
    }

    // The modifiers must match exactly, so Ctrl Z is not Ctrl Shift Z
    bool bCtrl = false;
    bool bShift = false;
    bool bAlt = false;
    FStringView KeyName;
    for (int32 Start = 0; Start < Shortcut.Len();)
    {
        const int32 Space = Shortcut.Find(" ", ECaseSensitivity::Sensitive, Start);
        const int32 End = Space == IndexNone ? Shortcut.Len() : Space;
        const FStringView Word = Shortcut.Mid(Start, End - Start);
        Start = End + 1;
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
        else if (!Word.IsEmpty())
        {
            KeyName = Word;
        }
    }
    const ImGuiIO& IO = ImGui::GetIO();
    if (IO.KeyCtrl != bCtrl || IO.KeyShift != bShift || IO.KeyAlt != bAlt)
    {
        return false;
    }
    const ImGuiKey Key = static_cast<ImGuiKey>(FindKey(KeyName));
    return Key != ImGuiKey_None && ImGui::IsKeyPressed(Key, false);
}

void LUILibrary::HoldShortcut(FStringView Shortcut)
{
    MUIContext::GetCurrent().HeldShortcuts.FindOrAdd(Shortcut) = ImGui::GetFrameCount();
}

void LUILibrary::HoldShortcuts()
{
    MUIContext::GetCurrent().ShortcutsHeldFrame = ImGui::GetFrameCount();
}

bool LUILibrary::IsShortcutHeld(FStringView Shortcut)
{
    const MUIContext& Context = MUIContext::GetCurrent();
    const int32 LastFrame = ImGui::GetFrameCount() - 1;
    if (Context.ShortcutsHeldFrame.IsSet() && Context.ShortcutsHeldFrame.GetValue() >= LastFrame)
    {
        return true;
    }
    const int32* const Frame = Context.HeldShortcuts.Find(Shortcut);
    return Frame != nullptr && *Frame >= LastFrame;
}

const FCommandDesc* LUILibrary::FindPressedCommand(const MCommandRegistry& Commands, TArrayView<const FString> Categories)
{
    for (const FCommandDesc& Command : Commands.GetCommands())
    {
        if (!Command.Shortcut.IsEmpty() && (Categories.IsEmpty() || Categories.Contains(Command.Category)) && IsShortcutPressed(Command.Shortcut)
            && !IsShortcutHeld(Command.Shortcut) && Commands.CanRun(Command.Id))
        {
            return &Command;
        }
    }
    return nullptr;
}

void LUILibrary::CopyToClipboard(FStringView Text)
{
    ImGui::SetClipboardText(FString(Text).GetCStr());
}

FString LUILibrary::GetClipboard()
{
    const char* const Text = ImGui::GetClipboardText();
    return Text != nullptr ? FString(Text) : FString();
}

FString LUILibrary::TakePressedShortcut()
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
    for (const FStringView Named : {"Del", "Esc", "Enter", "Space", "Tab", "Backspace", "Insert", "Home", "End", "PageUp", "PageDown", "Up", "Down", "Left", "Right", ",", "[", "]"})
    {
        Names.Add(FString(Named));
    }
    const ImGuiIO& Input = ImGui::GetIO();
    for (const FString& Name : Names)
    {
        const ImGuiKey Key = static_cast<ImGuiKey>(FindKey(Name));
        if (Key != ImGuiKey_None && ImGui::IsKeyPressed(Key, false))
        {
            return FString::Format("{}{}{}{}", Input.KeyCtrl ? "Ctrl " : "", Input.KeyShift ? "Shift " : "", Input.KeyAlt ? "Alt " : "", Name);
        }
    }
    return FString();
}

bool LUILibrary::BeginDragSource(FStringView Type, FStringView Payload)
{
    if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_None))
    {
        return false;
    }
    const FString TypeText(Type);
    ImGui::SetDragDropPayload(TypeText.GetCStr(), Payload.GetData(), Payload.Len(), ImGuiCond_Once);
    return true;
}

void LUILibrary::EndDragSource()
{
    ImGui::EndDragDropSource();
}

FUIDrop LUILibrary::GetDrop(FStringView Type)
{
    const ImVec2 Min = ImGui::GetItemRectMin();
    const ImVec2 Max = ImGui::GetItemRectMax();
    if (!ImGui::BeginDragDropTarget())
    {
        return FUIDrop();
    }
    const FUIDrop Drop = LUIImGuiLibrary::TakeDrop(Type, false);
    if (Drop.bOver)
    {
        ImGui::GetWindowDrawList()->AddRect(Min, Max, LUIImGuiLibrary::ToU32(GetStyle().Colors.Accent), Scaled(3.0f), ImDrawFlags_None, Scaled(1.5f));
    }
    return Drop;
}

TOptional<FString> LUILibrary::GetDragged(FStringView Type)
{
    const ImGuiPayload* const Payload = ImGui::GetDragDropPayload();
    const FString TypeText(Type);
    if (Payload == nullptr || !Payload->IsDataType(TypeText.GetCStr()))
    {
        return {};
    }
    return FString(FStringView(static_cast<const char*>(Payload->Data), static_cast<int32>(Payload->DataSize)));
}

int32 LUILibrary::FindKey(FStringView Name)
{
    if (Name.Len() == 1 && Name[0] >= 'A' && Name[0] <= 'Z')
    {
        return static_cast<ImGuiKey>(ImGuiKey_A + (Name[0] - 'A'));
    }
    if (Name.Len() == 1 && Name[0] >= '0' && Name[0] <= '9')
    {
        return static_cast<ImGuiKey>(ImGuiKey_0 + (Name[0] - '0'));
    }
    if (Name.Len() >= 2 && Name[0] == 'F')
    {
        const TOptional<int64> Number = Name.Mid(1).ToInt64();
        if (Number.IsSet() && Number.GetValue() >= 1 && Number.GetValue() <= 12)
        {
            return static_cast<ImGuiKey>(ImGuiKey_F1 + static_cast<int32>(Number.GetValue()) - 1);
        }
    }
    struct FNamedKey
    {
        const char* Name;
        ImGuiKey Key;
    };
    static constexpr FNamedKey NamedKeys[] = {
        {"Del", ImGuiKey_Delete},
        {"Delete", ImGuiKey_Delete},
        {"Esc", ImGuiKey_Escape},
        {"Escape", ImGuiKey_Escape},
        {"Enter", ImGuiKey_Enter},
        {"Space", ImGuiKey_Space},
        {"Tab", ImGuiKey_Tab},
        {"Backspace", ImGuiKey_Backspace},
        {"Insert", ImGuiKey_Insert},
        {"Home", ImGuiKey_Home},
        {"End", ImGuiKey_End},
        {"PageUp", ImGuiKey_PageUp},
        {"PageDown", ImGuiKey_PageDown},
        {"Up", ImGuiKey_UpArrow},
        {"Down", ImGuiKey_DownArrow},
        {"Left", ImGuiKey_LeftArrow},
        {"Right", ImGuiKey_RightArrow},
        {",", ImGuiKey_Comma},
        {"[", ImGuiKey_LeftBracket},
        {"]", ImGuiKey_RightBracket},
        {"`", ImGuiKey_GraveAccent},
    };
    for (const FNamedKey& Named : NamedKeys)
    {
        if (Name == Named.Name)
        {
            return Named.Key;
        }
    }
    return ImGuiKey_None;
}
