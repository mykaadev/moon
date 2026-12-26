#include "Editor/InputEditor/Widgets/WInputEditorWidget.h"

#include "Editor/InputEditor/Libraries/LInputEditorLibrary.h"
#include "Editor/InputEditor/Types/FInputEditorData.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"

// The menus of a row and of every input
static constexpr FStringView RowMenuId = "InputEditor.Row";
static constexpr FStringView InputMenuId = "InputEditor.Inputs";

// The shares of the width that the contexts and the actions take; the keys get the rest
static constexpr float ContextShare = 0.24f;
static constexpr float ActionShare = 0.34f;

WInputEditorWidget::WInputEditorWidget(MEditor& InEditor, FInputEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WInputEditorWidget::Draw(FVector2 Size)
{
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::BeginRegion("InputEditor.Problem", Size);
        LUILibrary::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    WMenuListWidget::Notify(LInputEditorLibrary::BeginFrame(Data, Editor));
    const float Contexts = LMathLibrary::Round(Size.X * ContextShare);
    const float Actions = LMathLibrary::Round(Size.X * ActionShare);
    DrawList(EInputList::Contexts, "Contexts", "Add Context\nA set of actions that the game turns on and off together, such as Play or Menu.",
        LInputEditorLibrary::GetContexts(Data), FVector2(Contexts, Size.Y));
    LUILibrary::SameLine(0.0f);
    DrawList(EInputList::Actions, "Actions", "Add Action\nSomething the player does, such as Jump. It asks for its key next.",
        LInputEditorLibrary::GetActions(Data), FVector2(Actions, Size.Y));
    LUILibrary::SameLine(0.0f);
    DrawList(EInputList::Keys, "Keys", "Add Key\nThen press a key, a mouse button or a gamepad button.", LInputEditorLibrary::GetKeys(Data),
        FVector2(Size.X - Contexts - Actions, Size.Y));
    DrawMenus();
    RunKeys();
    LInputEditorLibrary::EndFrame(Data);
}

void WInputEditorWidget::DrawList(
    EInputList List, FStringView Title, FStringView Hint, const TArray<FInputRowView>& Rows, FVector2 Size)
{
    LUILibrary::BeginRegion(FString::Format("InputEditor.{}", Title), Size, true);

    // What the rows belong to, and the button that adds one
    const FString Owner = List == EInputList::Contexts ? FString() : (List == EInputList::Actions ? Data.Context : Data.Action);
    const bool bKeys = List == EInputList::Keys;
    LUILibrary::TextInFont(Owner.IsEmpty() ? FString(Title) : FString::Format("{} of {}", Title, Owner), EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth({}, EUIIcon::Plus));
    if ((!bKeys || LInputEditorLibrary::FindAction(Data) != nullptr) && LUILibrary::IconButton(EUIIcon::Plus, Hint))
    {
        if (bKeys)
        {
            LInputEditorLibrary::StartWaiting(Data, Rows.Num());
        }
        else
        {
            LInputEditorLibrary::StartNaming(Data, List, true);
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
    if (LUILibrary::BeginTable(FString::Format("InputEditor.{}.Rows", Title), Columns, 0.0f, false))
    {
        for (int32 Index = 0; Index < Rows.Num(); ++Index)
        {
            DrawRow(List, Rows[Index], Index);
        }
        if (Data.Naming == List && Data.bNamingNew)
        {
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            if (List == EInputList::Actions)
            {
                LUILibrary::TableColumn();
            }
            DrawNameField();
        }
        LUILibrary::EndTable();
    }
    LUILibrary::EndRegion();
}

void WInputEditorWidget::DrawRow(EInputList List, const FInputRowView& Row, int32 Index)
{
    const bool bKeys = List == EInputList::Keys;
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    if (!Row.bWaiting)
    {
        if (LUILibrary::SelectableRow(FString::Format("Row.{}", Index), Row.bSelected))
        {
            LInputEditorLibrary::Select(Data, List, Index);
        }
        if (LUILibrary::WasDoubleClicked())
        {
            if (bKeys)
            {
                LInputEditorLibrary::StartWaiting(Data, Index);
            }
            else
            {
                LInputEditorLibrary::StartNaming(Data, List, false);
            }
        }
        if (LUILibrary::WasRightClicked())
        {
            LInputEditorLibrary::Select(Data, List, Index);
            OpenMenu = RowMenuId;
        }
        LUILibrary::Tooltip(FString::Format("{}\n{}", Row.Name.IsEmpty() ? FString("Key") : Row.Name,
            bKeys ? "Click to select. Double-click to press a new key. Right-click for more." : "Click to select. Double-click to rename. Right-click for more."));
    }
    if (List != EInputList::Contexts)
    {
        const FUIColors& Colors = LUILibrary::GetStyle().Colors;
        LUILibrary::Dot(Row.bLit ? Colors.Ok : Colors.Line);
        LUILibrary::TableColumn();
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
        LUILibrary::Text(Row.Name);
    }
    LUILibrary::TableColumn();
    LUILibrary::TextInFont(Row.Detail, EUIFont::Small, EUITone::Faint);
}

void WInputEditorWidget::DrawKey(const FInputRowView& Row, int32 Index)
{
    // The input, which a click asks for again; the arrow beside it lists what cannot be pressed
    const float Arrow = LUILibrary::GetButtonWidth({}, EUIIcon::ChevronDown);
    if (LUILibrary::WideButton(FString::Format("{}##Key.{}", Row.Name, Index), Row.bWaiting ? EUIButton::Primary : EUIButton::Secondary,
            EUIIcon::None, Row.bWaiting ? 0.0f : Arrow + LUILibrary::Scaled(2.0f))
        && !Row.bWaiting)
    {
        LInputEditorLibrary::Select(Data, EInputList::Keys, Index);
        LInputEditorLibrary::StartWaiting(Data, Index);
    }
    if (Row.bWaiting)
    {
        Data.bOverWaiting = LUILibrary::IsHovered();
        LUILibrary::Tooltip("Press a key, a gamepad button or a stick. For a mouse button, click here with it.\nA click anywhere else leaves it.");
        return;
    }
    LUILibrary::Tooltip("Click, then press another key");
    LUILibrary::SameLine(2.0f);
    {
        const MUIIdScope Scope(FString::Format("Key.{}", Index));
        if (LUILibrary::IconButton(EUIIcon::ChevronDown, "Choose from a List"))
        {
            LInputEditorLibrary::Select(Data, EInputList::Keys, Index);
            OpenMenu = InputMenuId;
        }
    }

    // What it drives: a click turns to the next way
    LUILibrary::TableColumn();
    const FInputActionDesc* const Action = LInputEditorLibrary::FindAction(Data);
    if (Row.Direction != IndexNone && Action != nullptr)
    {
        const TArrayView<const FStringView> Ways = LInputEditorLibrary::GetDirections(Action->Type);
        if (LUILibrary::WideButton(FString::Format("{}##Way.{}", Ways[Row.Direction], Index), EUIButton::Ghost))
        {
            LInputEditorLibrary::Select(Data, EInputList::Keys, Index);
            LInputEditorLibrary::SetDirection(*LInputEditorLibrary::FindKey(Data), (Row.Direction + 1) % Ways.Num());
            WMenuListWidget::Notify(LInputEditorLibrary::Save(Data, Editor, FString::Format("Turn {}", Row.Name)));
        }
        LUILibrary::Tooltip("What the key drives. Click for the next way");
    }
    LUILibrary::TableColumn();
    LUILibrary::TextInFont(Row.Detail, EUIFont::Small, EUITone::Faint);
    LUILibrary::TableColumn();
    const MUIIdScope Scope(FString::Format("Key.{}", Index));
    if (LUILibrary::IconButton(EUIIcon::X, "Remove This Binding\nRemoves this key from the action."))
    {
        LInputEditorLibrary::Select(Data, EInputList::Keys, Index);
        WMenuListWidget::Notify(LInputEditorLibrary::Delete(Data, Editor, EInputList::Keys));
    }
}

void WInputEditorWidget::DrawNameField()
{
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    FString Name = LInputEditorLibrary::GetNameToChange(Data);
    FUIValueField Options;
    Options.bFocus = LInputEditorLibrary::TakeNameFocus(Data);
    Options.Check = [this](FStringView Typed)
    {
        return LInputEditorLibrary::CheckName(Data, Typed);
    };
    if (LUILibrary::ValueField("InputEditor.Name", Name, Options) != EUIFieldEvent::None)
    {
        WMenuListWidget::Notify(LInputEditorLibrary::EndNaming(Data, Editor, Name));
    }
}

void WInputEditorWidget::DrawMenus()
{
    if (!OpenMenu.IsEmpty())
    {
        LUILibrary::OpenPopupMenu(OpenMenu);
        OpenMenu = {};
    }
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return LInputEditorLibrary::RunMenuItem(Data, Editor, Data.List, Item);
    };
    if (LUILibrary::BeginPopupMenu(RowMenuId))
    {
        const TArray<FMenuItem> Items = LInputEditorLibrary::BuildRowMenu(Data.List);
        WMenuListWidget::DrawAndRun(Items, Run);
        LUILibrary::EndPopupMenu();
    }
    if (LUILibrary::BeginPopupMenu(InputMenuId))
    {
        const TArray<FMenuItem> Items = LInputEditorLibrary::BuildInputMenu();
        WMenuListWidget::DrawAndRun(Items, Run);
        LUILibrary::EndPopupMenu();
    }
}

void WInputEditorWidget::RunKeys()
{
    if (!LUILibrary::IsPanelFocused() || Data.Waiting.IsSet() || Data.Naming.IsSet())
    {
        return;
    }
    LUILibrary::HoldShortcut("F2");
    LUILibrary::HoldShortcut("Del");
    if (LUILibrary::IsShortcutPressed("F2"))
    {
        LInputEditorLibrary::StartNaming(Data, Data.List, false);
    }
    if (LUILibrary::IsShortcutPressed("Del"))
    {
        WMenuListWidget::Notify(LInputEditorLibrary::Delete(Data, Editor, Data.List));
    }
}
