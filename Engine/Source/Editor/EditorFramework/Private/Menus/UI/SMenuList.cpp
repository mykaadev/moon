#include "Menus/UI/SMenuList.h"

#include "EditorContext/MEditorContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIMenuSearch.h"

FMenuChoice SMenuList::Draw(TArrayView<const FMenuItem> Items)
{
    FMenuChoice Choice;
    int32 Closed = 0;

    // Enter in a field runs the action that follows it
    bool bEntered = false;
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        const FMenuItem& Item = Items[Index];

        // Inside a submenu that is not open, only the nesting counts
        if (Closed > 0)
        {
            Closed += Item.Type == EMenuItemType::SubmenuBegin ? 1 : (Item.Type == EMenuItemType::SubmenuEnd ? -1 : 0);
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
                SUI::ClosePopup();
            }
            bEntered = false;
            break;
        case EMenuItemType::Unavailable:
            (void)SUI::MenuItem(Item.Label, Item.Shortcut, false, false);
            SUI::Tooltip(Item.Tooltip);
            break;
        case EMenuItemType::Header:
            SUI::TextInFont(Item.Label, EUIFont::Small, EUITone::Faint);
            SUI::Separator();
            break;
        case EMenuItemType::Section:
            SUI::SectionLabel(Item.Label);
            break;
        case EMenuItemType::Separator:
            SUI::Separator();
            break;
        case EMenuItemType::Note:
            SUI::TextInFont(Item.Label, EUIFont::Small, EUITone::Faint);
            break;
        case EMenuItemType::SubmenuBegin:
            Closed = SUI::BeginMenu(Item.Label, Item.bEnabled) ? 0 : 1;
            break;
        case EMenuItemType::SubmenuEnd:
            SUI::EndMenu();
            break;
        case EMenuItemType::Field:
            if (TOptional<FString> Text = DrawField(Item, Index); Text.IsSet())
            {
                Choice.Index = Index;
                Choice.Value = MoveTemp(Text.GetValue());
            }
            bEntered = SUI::WasEntered();
            break;
        }
    }
    return Choice;
}

FMenuChoice SMenuList::DrawSearched(TArrayView<const FMenuItem> Items, FStringView Hint)
{
    FMenuChoice Choice;
    {
        SUIMenuSearch Search(Hint, SUI::Scaled(250.0f));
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
                SUI::SectionLabel(Section);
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
        SUI::ClosePopup();
    }
    return Choice;
}

void SMenuList::DrawAndRun(TArrayView<const FMenuItem> Items, const TFunction<TResult<FString>(const FMenuItem&, const FMenuChoice&)>& Run)
{
    const FMenuChoice Choice = Draw(Items);
    if (!Choice.IsSet())
    {
        return;
    }
    Notify(Run(Items[Choice.Index], Choice));
}

void SMenuList::DrawExtensions(MEditorContext& Editor, FStringView Menu, const MCommandArguments& Subject)
{
    TArray<FMenuItem> Items;
    FMenus::AddExtensions(Items, Editor, Menu, Subject);
    if (const FMenuChoice Choice = Draw(Items); Choice.IsSet())
    {
        Notify(FMenus::Run(Editor, Items[Choice.Index]));
    }
}

void SMenuList::Notify(const TResult<FString>& Result)
{
    if (Result.IsError())
    {
        SUI::Notify(EUINotify::Warning, Result.GetError().Message);
    }
    else if (!Result->IsEmpty())
    {
        SUI::Notify(EUINotify::Info, *Result);
    }
}

bool SMenuList::DrawChoosable(const FMenuItem& Item)
{
    const bool bChosen = Item.Tone == EUITone::Normal
        ? SUI::MenuItem(Item.Label, Item.Shortcut, Item.bChecked, Item.bEnabled, Item.Badge)
        : SUI::ToneMenuItem(Item.Label, Item.Shortcut, Item.Tone, Item.bEnabled);
    if (!Item.Tooltip.IsEmpty())
    {
        SUI::Tooltip(Item.Tooltip);
    }
    return bChosen;
}

TOptional<FString> SMenuList::DrawField(const FMenuItem& Item, int32 Index)
{
    FString Text = Item.Value;
    SUI::SetNextWidth(SUI::Scaled(140.0f));
    const bool bTyped = SUI::TextField(FString::Format("MenuField.{}", Index), Text, Item.Label);
    if (Item.bSameLine)
    {
        SUI::SameLine();
    }
    return bTyped ? TOptional<FString>(MoveTemp(Text)) : TOptional<FString>();
}
