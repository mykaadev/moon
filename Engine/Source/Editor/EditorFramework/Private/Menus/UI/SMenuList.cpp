#include "Menus/UI/SMenuList.h"

#include "EditorContext/MEditorContext.h"
#include "UI/Widgets/SUI.h"

FMenuChoice SMenuList::Draw(TArrayView<const FMenuItem> Items)
{
    FMenuChoice Choice;
    int32 Closed = 0;
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        const FMenuItem& Item = Items[Index];

        // Inside a submenu that is not open, only the nesting counts
        if (Closed > 0)
        {
            Closed += Item.Kind == EMenuItemKind::SubmenuBegin ? 1 : (Item.Kind == EMenuItemKind::SubmenuEnd ? -1 : 0);
            continue;
        }
        switch (Item.Kind)
        {
        case EMenuItemKind::Command:
        case EMenuItemKind::Lines:
        case EMenuItemKind::Action:
            if (DrawChoosable(Item))
            {
                Choice.Index = Index;
            }
            break;
        case EMenuItemKind::Unavailable:
            (void)SUI::MenuItem(Item.Label, Item.Shortcut, false, false);
            SUI::Tooltip(Item.Tooltip);
            break;
        case EMenuItemKind::Header:
            SUI::TextInFont(Item.Label, EUIFont::Small, EUITone::Faint);
            SUI::Separator();
            break;
        case EMenuItemKind::Section:
            SUI::SectionLabel(Item.Label);
            break;
        case EMenuItemKind::Separator:
            SUI::Separator();
            break;
        case EMenuItemKind::Note:
            SUI::TextInFont(Item.Label, EUIFont::Small, EUITone::Faint);
            break;
        case EMenuItemKind::SubmenuBegin:
            Closed = SUI::BeginMenu(Item.Label, Item.bEnabled) ? 0 : 1;
            break;
        case EMenuItemKind::SubmenuEnd:
            SUI::EndMenu();
            break;
        case EMenuItemKind::Field:
            if (TOptional<FString> Text = DrawField(Item, Index); Text.IsSet())
            {
                Choice = {.Index = Index, .Value = MoveTemp(Text.GetValue())};
            }
            break;
        }
    }
    return Choice;
}

void SMenuList::DrawAndRun(TArrayView<const FMenuItem> Items, const TFunction<FRunResult(const FMenuItem&, const FMenuChoice&)>& Run)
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

void SMenuList::Notify(const FRunResult& Result)
{
    if (!Result.Message.IsEmpty())
    {
        SUI::Notify(Result.Kind, Result.Message);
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
