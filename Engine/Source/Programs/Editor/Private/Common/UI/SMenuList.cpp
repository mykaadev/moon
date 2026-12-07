#include "Common/UI/SMenuList.h"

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
            if (Item.Tone == EUITone::Normal ? SUI::MenuItem(Item.Label, Item.Shortcut, Item.bChecked, Item.bEnabled) : SUI::ToneMenuItem(Item.Label, Item.Shortcut, Item.Tone, Item.bEnabled))
            {
                Choice.Index = Index;
            }
            if (!Item.Tooltip.IsEmpty())
            {
                SUI::Tooltip(Item.Tooltip);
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
        {
            FString Text = Item.Value;
            SUI::SetNextWidth(SUI::Scaled(140.0f));
            if (SUI::TextField(FString::Format("MenuField.{}", Index), Text, Item.Label))
            {
                Choice = {.Index = Index, .Value = Text};
            }
            if (Item.bSameLine)
            {
                SUI::SameLine();
            }
            break;
        }
        }
    }
    return Choice;
}

void SMenuList::DrawAndRun(TArrayView<const FMenuItem> Items, const TFunction<FMenus::FRunResult(const FMenuItem&, const FMenuChoice&)>& Run)
{
    const FMenuChoice Choice = Draw(Items);
    if (!Choice.IsSet())
    {
        return;
    }
    const FMenus::FRunResult Result = Run(Items[Choice.Index], Choice);
    if (!Result.Message.IsEmpty())
    {
        SUI::Notify(Result.Kind, Result.Message);
    }
}
