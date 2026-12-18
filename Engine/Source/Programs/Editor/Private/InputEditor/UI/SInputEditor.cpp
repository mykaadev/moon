#include "InputEditor/UI/SInputEditor.h"

#include "InputEditor/Data/FInputEditorData.h"
#include "InputEditor/Library/FInputEditor.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "UI/Widgets/SUI.h"

// The menus of a row and of every input
static constexpr FStringView RowMenuId = "InputEditor.Row";
static constexpr FStringView InputMenuId = "InputEditor.Inputs";

// The shares of the width that the contexts and the actions take; the keys get the rest
static constexpr float ContextShare = 0.24f;
static constexpr float ActionShare = 0.34f;

SInputEditor::SInputEditor(MEditor& InEditor, FInputEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void SInputEditor::Draw(FVector2 Size)
{
    if (!Data.Problem.IsEmpty())
    {
        SUI::BeginRegion("InputEditor.Problem", Size);
        SUI::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        SUI::EndRegion();
        return;
    }
    SMenuList::Notify(FInputEditor::BeginFrame(Data, Editor));
    const float Contexts = FMath::Round(Size.X * ContextShare);
    const float Actions = FMath::Round(Size.X * ActionShare);
    DrawList(EInputList::Contexts, "Contexts", "Add Context\nA set of actions that the game turns on and off together, such as Play or Menu.",
        FInputEditor::GetContexts(Data), FVector2(Contexts, Size.Y));
    SUI::SameLine(0.0f);
    DrawList(EInputList::Actions, "Actions", "Add Action\nSomething the player does, such as Jump. It asks for its key next.",
        FInputEditor::GetActions(Data), FVector2(Actions, Size.Y));
    SUI::SameLine(0.0f);
    DrawList(EInputList::Keys, "Keys", "Add Key\nThen press a key, a mouse button or a gamepad button.", FInputEditor::GetKeys(Data),
        FVector2(Size.X - Contexts - Actions, Size.Y));
    DrawMenus();
    RunKeys();
    FInputEditor::EndFrame(Data);
}

void SInputEditor::DrawList(
    EInputList List, FStringView Title, FStringView Hint, const TArray<FInputRowView>& Rows, FVector2 Size)
{
    SUI::BeginRegion(FString::Format("InputEditor.{}", Title), Size, true);

    // What the rows belong to, and the button that adds one
    const FString Owner = List == EInputList::Contexts ? FString() : (List == EInputList::Actions ? Data.Context : Data.Action);
    const bool bKeys = List == EInputList::Keys;
    SUI::TextInFont(Owner.IsEmpty() ? FString(Title) : FString::Format("{} of {}", Title, Owner), EUIFont::Strong);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth({}, EUIIcon::Plus));
    if ((!bKeys || FInputEditor::FindAction(Data) != nullptr) && SUI::IconButton(EUIIcon::Plus, Hint))
    {
        if (bKeys)
        {
            FInputEditor::StartWaiting(Data, Rows.Num());
        }
        else
        {
            FInputEditor::StartNaming(Data, List, true);
        }
    }

    static constexpr FUIColumn ContextColumns[] = {FUIColumn::Stretched("Name"), FUIColumn::Fixed("Priority", 32.0f)};
    static constexpr FUIColumn ActionColumns[] = {
        FUIColumn::Fixed("", 16.0f), FUIColumn::Stretched("Name"), FUIColumn::Fixed("Value", 64.0f)};
    static constexpr FUIColumn KeyColumns[] = {FUIColumn::Fixed("", 16.0f), FUIColumn::Stretched("Key"),
        FUIColumn::Fixed("Drives", 64.0f), FUIColumn::Fixed("Fires", 64.0f), FUIColumn::Fixed("", 24.0f)};
    const TArrayView<const FUIColumn> Columns = bKeys
        ? TArrayView<const FUIColumn>(KeyColumns)
        : (List == EInputList::Actions ? TArrayView<const FUIColumn>(ActionColumns) : TArrayView<const FUIColumn>(ContextColumns));
    if (SUI::BeginTable(FString::Format("InputEditor.{}.Rows", Title), Columns, 0.0f, false))
    {
        for (int32 Index = 0; Index < Rows.Num(); ++Index)
        {
            DrawRow(List, Rows[Index], Index);
        }
        if (Data.Naming == List && Data.bNamingNew)
        {
            SUI::TableRow();
            SUI::TableColumn();
            if (List == EInputList::Actions)
            {
                SUI::TableColumn();
            }
            DrawNameField();
        }
        SUI::EndTable();
    }
    SUI::EndRegion();
}

void SInputEditor::DrawRow(EInputList List, const FInputRowView& Row, int32 Index)
{
    const bool bKeys = List == EInputList::Keys;
    SUI::TableRow();
    SUI::TableColumn();
    if (!Row.bWaiting)
    {
        if (SUI::SelectableRow(FString::Format("Row.{}", Index), Row.bSelected))
        {
            FInputEditor::Select(Data, List, Index);
        }
        if (SUI::WasDoubleClicked())
        {
            if (bKeys)
            {
                FInputEditor::StartWaiting(Data, Index);
            }
            else
            {
                FInputEditor::StartNaming(Data, List, false);
            }
        }
        if (SUI::WasRightClicked())
        {
            FInputEditor::Select(Data, List, Index);
            OpenMenu = RowMenuId;
        }
        SUI::Tooltip(FString::Format("{}\n{}", Row.Name.IsEmpty() ? FString("Key") : Row.Name,
            bKeys ? "Click to select. Double-click to press a new key. Right-click for more." : "Click to select. Double-click to rename. Right-click for more."));
    }
    if (List != EInputList::Contexts)
    {
        const FUIColors& Colors = SUI::GetStyle().Colors;
        SUI::Dot(Row.bLit ? Colors.Ok : Colors.Line);
        SUI::TableColumn();
    }
    if (bKeys)
    {
        DrawKey(Row, Index);
        return;
    }
    if (Row.bSelected && Data.Naming == List && !Data.bNamingNew)
    {
        DrawNameField();
    }
    else
    {
        SUI::Text(Row.Name);
    }
    SUI::TableColumn();
    SUI::TextInFont(Row.Detail, EUIFont::Small, EUITone::Faint);
}

void SInputEditor::DrawKey(const FInputRowView& Row, int32 Index)
{
    // The input, which a click asks for again; the arrow beside it lists what cannot be pressed
    const float Arrow = SUI::GetButtonWidth({}, EUIIcon::ChevronDown);
    if (SUI::WideButton(FString::Format("{}##Key.{}", Row.Name, Index), Row.bWaiting ? EUIButton::Primary : EUIButton::Secondary,
            EUIIcon::None, Row.bWaiting ? 0.0f : Arrow + SUI::Scaled(2.0f))
        && !Row.bWaiting)
    {
        FInputEditor::Select(Data, EInputList::Keys, Index);
        FInputEditor::StartWaiting(Data, Index);
    }
    if (Row.bWaiting)
    {
        Data.bOverWaiting = SUI::IsHovered();
        SUI::Tooltip("Press a key, a gamepad button or a stick. For a mouse button, click here with it.\nA click anywhere else leaves it.");
        return;
    }
    SUI::Tooltip("Click, then press another key");
    SUI::SameLine(2.0f);
    {
        const SUIIdScope Scope(FString::Format("Key.{}", Index));
        if (SUI::IconButton(EUIIcon::ChevronDown, "Choose from a List"))
        {
            FInputEditor::Select(Data, EInputList::Keys, Index);
            OpenMenu = InputMenuId;
        }
    }

    // What it drives: a click turns to the next way
    SUI::TableColumn();
    const FInputActionDesc* const Action = FInputEditor::FindAction(Data);
    if (Row.Direction != IndexNone && Action != nullptr)
    {
        const TArrayView<const FStringView> Ways = FInputEditor::GetDirections(Action->Type);
        if (SUI::WideButton(FString::Format("{}##Way.{}", Ways[Row.Direction], Index), EUIButton::Ghost))
        {
            FInputEditor::Select(Data, EInputList::Keys, Index);
            FInputEditor::SetDirection(*FInputEditor::FindKey(Data), (Row.Direction + 1) % Ways.Num());
            SMenuList::Notify(FInputEditor::Save(Data, Editor, FString::Format("Turn {}", Row.Name)));
        }
        SUI::Tooltip("What the key drives. Click for the next way");
    }
    SUI::TableColumn();
    SUI::TextInFont(Row.Detail, EUIFont::Small, EUITone::Faint);
    SUI::TableColumn();
    const SUIIdScope Scope(FString::Format("Key.{}", Index));
    if (SUI::IconButton(EUIIcon::X, "Remove This Binding\nRemoves this key from the action."))
    {
        FInputEditor::Select(Data, EInputList::Keys, Index);
        SMenuList::Notify(FInputEditor::Delete(Data, Editor, EInputList::Keys));
    }
}

void SInputEditor::DrawNameField()
{
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    FString Name = FInputEditor::GetNameToChange(Data);
    FUIValueField Options;
    Options.bFocus = FInputEditor::TakeNameFocus(Data);
    Options.Check = [this](FStringView Typed)
    {
        return FInputEditor::CheckName(Data, Typed);
    };
    if (SUI::ValueField("InputEditor.Name", Name, Options) != EUIFieldEvent::None)
    {
        SMenuList::Notify(FInputEditor::EndNaming(Data, Editor, Name));
    }
}

void SInputEditor::DrawMenus()
{
    if (!OpenMenu.IsEmpty())
    {
        SUI::OpenPopupMenu(OpenMenu);
        OpenMenu = {};
    }
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return FInputEditor::RunMenuItem(Data, Editor, Data.List, Item);
    };
    if (SUI::BeginPopupMenu(RowMenuId))
    {
        const TArray<FMenuItem> Items = FInputEditor::BuildRowMenu(Data.List);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
    if (SUI::BeginPopupMenu(InputMenuId))
    {
        const TArray<FMenuItem> Items = FInputEditor::BuildInputMenu();
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
}

void SInputEditor::RunKeys()
{
    if (!SUI::IsPanelFocused() || Data.Waiting.IsSet() || Data.Naming.IsSet())
    {
        return;
    }
    SUI::HoldShortcut("F2");
    SUI::HoldShortcut("Del");
    if (SUI::IsShortcutPressed("F2"))
    {
        FInputEditor::StartNaming(Data, Data.List, false);
    }
    if (SUI::IsShortcutPressed("Del"))
    {
        SMenuList::Notify(FInputEditor::Delete(Data, Editor, Data.List));
    }
}
