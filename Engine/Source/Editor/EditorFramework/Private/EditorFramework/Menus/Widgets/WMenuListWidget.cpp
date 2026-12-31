#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"

#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUIMenuSearchWidget.h"

// How far Type opens or closes something that holds the items after it
static int32 GetNesting(EMenuItemType Type)
{
    switch (Type)
    {
    case EMenuItemType::SubmenuBegin:
    case EMenuItemType::FoldBegin:
        return 1;
    case EMenuItemType::SubmenuEnd:
    case EMenuItemType::FoldEnd:
        return -1;
    default:
        return 0;
    }
}

FMenuChoice WMenuListWidget::Draw(TArrayView<const FMenuItem> Items)
{
    FMenuChoice Choice;
    int32 Closed = 0;

    // Enter in a field runs the action that follows it
    bool bEntered = false;
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        const FMenuItem& Item = Items[Index];
        // Inside a submenu or a fold that is not open, only the nesting counts
        if (Closed > 0)
        {
            Closed += GetNesting(Item.Type);
            continue;
        }
        switch (Item.Type)
        {
        case EMenuItemType::Command:
        case EMenuItemType::Lines:
        case EMenuItemType::Action:
            if (DrawChoosable(Item))
            {
                Choice.Index = Index;
            }
            else if (bEntered && Item.bEnabled)
            {
                Choice.Index = Index;
                LUILibrary::ClosePopup();
            }
            bEntered = false;
            break;
        case EMenuItemType::Unavailable:
            (void)LUILibrary::MenuItem(Item.Label, Item.Shortcut, false, false);
            LUILibrary::Tooltip(Item.Tooltip);
            break;
        case EMenuItemType::Header:
            LUILibrary::TextInFont(Item.Label, EUIFont::Small, EUITone::Muted);
            break;
        case EMenuItemType::Section:
            LUILibrary::MenuSection(Item.Label);
            break;
        case EMenuItemType::Separator:
            LUILibrary::Separator();
            break;
        case EMenuItemType::Note:
            LUILibrary::TextInFont(Item.Label, EUIFont::Small, EUITone::Faint);
            break;
        case EMenuItemType::SubmenuBegin:
            Closed = LUILibrary::BeginMenu(Item.Label, Item.bEnabled) ? 0 : 1;
            break;
        case EMenuItemType::SubmenuEnd:
            LUILibrary::EndMenu();
            break;
        case EMenuItemType::FoldBegin:
            Closed = LUILibrary::BeginMenuFold(Item.Label, Item.Value) ? 0 : 1;
            break;
        case EMenuItemType::FoldEnd:
            LUILibrary::EndMenuFold();
            break;
        case EMenuItemType::Field:
            if (TOptional<FString> Text = DrawField(Item, Index); Text.IsSet())
            {
                Choice.Index = Index;
                Choice.Value = MoveTemp(Text.GetValue());
            }
            bEntered = LUILibrary::WasEntered();
            break;
        }
    }
    return Choice;
}

FMenuChoice WMenuListWidget::DrawSearched(TArrayView<const FMenuItem> Items, FStringView Hint)
{
    FMenuChoice Choice;
    {
        WUIMenuSearchWidget Search(Hint, LUILibrary::Scaled(250.0f));
        FStringView Section;
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            // A section shows with its first row that matches
            const FMenuItem& Item = Items[Index];
            if (Item.Type == EMenuItemType::Section)
            {
                Section = Item.Label;
                continue;
            }
            if (!Search.Shows(Item.Label))
            {
                continue;
            }
            if (!Section.IsEmpty())
            {
                LUILibrary::MenuSection(Section);
                Section = FStringView();
            }
            const bool bClicked = DrawChoosable(Item);
            if (Search.WasPicked() || bClicked)
            {
                Choice.Index = Index;
            }
        }
    }
    if (Choice.IsSet())
    {
        LUILibrary::ClosePopup();
    }
    return Choice;
}

void WMenuListWidget::DrawAndRun(TArrayView<const FMenuItem> Items, const TFunction<TResult<FString>(const FMenuItem&, const FMenuChoice&)>& Run)
{
    const FMenuChoice Choice = Draw(Items);
    if (!Choice.IsSet())
    {
        return;
    }
    Notify(Run(Items[Choice.Index], Choice));
}

void WMenuListWidget::Notify(const TResult<FString>& Result)
{
    if (Result.IsError())
    {
        LUILibrary::Notify(EUINotify::Warning, Result.GetError().Message);
    }
    else if (!Result->IsEmpty())
    {
        LUILibrary::Notify(EUINotify::Info, *Result);
    }
}

bool WMenuListWidget::DrawChoosable(const FMenuItem& Item)
{
    if (Item.Pick != EMenuItemPick::Closes)
    {
        const bool bPicked = Item.Pick == EMenuItemPick::Switch
            ? LUILibrary::MenuSwitch(Item.Label, Item.bChecked, Item.bEnabled)
            : LUILibrary::MenuChoice(Item.Label, Item.bChecked, Item.bEnabled);
        LUILibrary::Tooltip(Item.Tooltip);
        return bPicked;
    }
    const bool bChosen = Item.Tone == EUITone::Normal
        ? LUILibrary::MenuItem(Item.Label, Item.Shortcut, Item.bChecked, Item.bEnabled, Item.Badge, Item.Icon)
        : LUILibrary::ToneMenuItem(Item.Label, Item.Shortcut, Item.Tone, Item.bEnabled);
    if (!Item.Tooltip.IsEmpty())
    {
        LUILibrary::Tooltip(Item.Tooltip);
    }
    return bChosen;
}

TOptional<FString> WMenuListWidget::DrawField(const FMenuItem& Item, int32 Index)
{
    FString Text = Item.Value;
    LUILibrary::SetNextWidth(LUILibrary::Scaled(140.0f));
    const bool bTyped = LUILibrary::TextField(FString::Format("MenuField.{}", Index), Text, Item.Label);
    if (Item.bSameLine)
    {
        LUILibrary::SameLine();
    }
    return bTyped ? TOptional<FString>(MoveTemp(Text)) : TOptional<FString>();
}
