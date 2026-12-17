#include "CommandPalette/UI/SCommandPalette.h"

#include "CommandPalette/Library/FPalette.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The id of the palette's dialog
static constexpr FStringView PaletteId = "CommandPalette";

SCommandPalette::SCommandPalette(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
}

void SCommandPalette::Open(FStringView Query)
{
    FPalette::RequestOpen(Data, Query);
}

void SCommandPalette::NoteOpened(FAssetId Id)
{
    FPalette::NoteOpened(Data, Editor, Id);
}

void SCommandPalette::DrawOverlay()
{
    if (FPalette::TakeOpenRequest(Data))
    {
        SUI::OpenConfirm(PaletteId);
    }
    if (!SUI::BeginTopDialog(PaletteId))
    {
        return;
    }
    const EUIFieldEvent Event = DrawSearch();
    const bool bClicked = DrawItems();
    if (bClicked || Event == EUIFieldEvent::Submitted)
    {
        RunChosen();
    }
    else if (Event == EUIFieldEvent::Cancelled && FPalette::GoBack(Data))
    {
        SUI::CloseDialog();
    }
    else if (SUI::IsShortcutPressed("Ctrl B", true) && FPalette::Browse(Data, Editor))
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();
}

EUIFieldEvent SCommandPalette::DrawSearch()
{
    SUI::Indent(12.0f);
    SUI::AlignToFields();
    SUI::Icon(EUIIcon::Search, EUITone::Faint);
    SUI::SameLine(8.0f);

    // The scope sits at the end of the field
    const FString Scope = FPalette::GetScope(Data, Editor);
    const float ScopeWidth = Scope.IsEmpty() ? 0.0f : SUI::MeasureText(Scope, EUIFont::Small) + SUI::Scaled(8.0f);
    SUI::SetNextWidth(SUI::Scaled(Width - 52.0f) - ScopeWidth);
    const FString Before = FPalette::GetQuery(Data);
    FString Query = Before;
    const EUIFieldEvent Event = SUI::CommandField("Palette.Search", Query, "Search or run\xE2\x80\xA6", FPalette::TakeFocus(Data),
        [this](EUIFieldKey Key)
    {
        return FPalette::OnKey(Data, Editor, Key);
    }, EUIFont::Text);
    SUI::Tooltip("> commands \xC2\xB7 / assets \xC2\xB7 @ entities\nSettings and panels need no sign.");

    // Escape puts the field's first text back, which is not a search
    if (Event != EUIFieldEvent::Cancelled && Query != Before)
    {
        FPalette::SetQuery(Data, Query);
    }
    if (!Scope.IsEmpty())
    {
        SUI::SameLine(8.0f);
        SUI::TextInFont(Scope, EUIFont::Small, EUITone::Faint);
    }
    SUI::Unindent(12.0f);
    return Event;
}

bool SCommandPalette::DrawItems()
{
    const TArray<FPaletteItem>& Items = FPalette::GetItems(Data, Editor);
    const bool bMoved = FPalette::TakeMoved(Data);
    const float Step = SUI::Scaled(RowHeight) + SUI::GetItemSpacing().Y;
    int32 Lines = FMath::Max(Items.Num(), 1);
    for (const FPaletteItem& Item : Items)
    {
        Lines += Item.Head.IsEmpty() ? 0 : 1;
    }
    const float Height = FMath::Min(Step * static_cast<float>(Lines) + SUI::Scaled(10.0f), SUI::Scaled(MaxListHeight));
    bool bClicked = false;
    SUI::BeginPanel("Palette.List", FVector2(SUI::Scaled(Width), Height), EUISurface::Panel, false);
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        if (!Items[Index].Head.IsEmpty())
        {
            SUI::AlignToFields();
            SUI::SectionLabel(Items[Index].Head);
        }
        bClicked = DrawItem(Items[Index], Index) || bClicked;
        if (bMoved && Index == FPalette::GetChosen(Data))
        {
            SUI::KeepLastVisible();
        }
    }
    if (Items.IsEmpty())
    {
        SUI::AlignToFields();
        SUI::Text(FPalette::GetQuery(Data).IsEmpty() ? FString("Type to search.")
                                                     : FString::Format("No match for \"{}\".", FPalette::GetQuery(Data)), EUITone::Faint);
    }
    SUI::EndPanel();
    return bClicked;
}

bool SCommandPalette::DrawItem(const FPaletteItem& Item, int32 Index)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas(FString::Format("Palette.{}", Index), FVector2(SUI::GetAvailableSize().X, SUI::Scaled(RowHeight)));
    const FVector2 Size = Canvas.GetSize();
    if (Canvas.IsHovered() && Canvas.HasMouseMoved())
    {
        FPalette::Choose(Data, Index);
    }
    if (Index == FPalette::GetChosen(Data))
    {
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Accent.WithAlpha(41), SUI::Scaled(3.0f));
    }
    else if (Index % 2 == 1)
    {
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.RowAlt);
    }
    if (Item.bUnsaved)
    {
        Canvas.FillCircle(FVector2(SUI::Scaled(5.0f), Size.Y * 0.5f), SUI::Scaled(2.5f), Colors.Accent);
    }
    const bool bOff = !Item.Reason.IsEmpty();
    Canvas.Icon(Item.Icon, FVector2(SUI::Scaled(19.0f), Size.Y * 0.5f), SUI::Scaled(14.0f), bOff ? Colors.TextQuiet : Item.IconColor);

    // The keys at the end, then the name and where it is
    float Right = Size.X - SUI::Scaled(8.0f);
    if (!Item.Key.IsEmpty())
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        const float KeyWidth = SUI::MeasureText(Item.Key, EUIFont::MonoSmall);
        Canvas.Text(FVector2(Right - KeyWidth, (Size.Y - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f), Item.Key, Colors.TextMuted);
        Right -= KeyWidth + SUI::Scaled(10.0f);
    }
    const float NameEnd = DrawName(Canvas, Item, SUI::Scaled(32.0f), Right, (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f);
    const float ContextStart = NameEnd + SUI::Scaled(8.0f);
    if (ContextStart < Right)
    {
        const SUIFontScope Font(EUIFont::Small);
        const float Line = SUI::GetLineHeight(EUIFont::Small);
        Canvas.TextInBox(FVector2(ContextStart, (Size.Y - Line) * 0.5f), FVector2(Right, (Size.Y + Line) * 0.5f), Item.Context, Colors.TextFaint);
    }
    const FString& Tip = bOff ? Item.Reason : Item.Tip;
    SUI::Tooltip(Tip.IsEmpty() ? Item.Name : FString::Format("{}\n{}", Item.Name, Tip));
    return Canvas.WasClicked();
}

float SCommandPalette::DrawName(const SUICanvas& Canvas, const FPaletteItem& Item, float X, float Right, float Top)
{
    // Runs of letters that match and that do not
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FColor Plain = Item.Reason.IsEmpty() ? Colors.Text : Colors.TextFaint;
    const float Bottom = Top + SUI::GetLineHeight(EUIFont::Text);
    const FStringView Name = Item.Name;
    for (int32 Start = 0; Start < Name.Len() && X < Right;)
    {
        const bool bLit = Item.Lit.Contains(Start);
        int32 End = Start + 1;
        while (End < Name.Len() && Item.Lit.Contains(End) == bLit)
        {
            ++End;
        }
        const FString Part(Name.Mid(Start, End - Start));
        Canvas.TextInBox(FVector2(X, Top), FVector2(Right, Bottom), Part, bLit ? Colors.Accent : Plain);
        X += SUI::MeasureText(Part, EUIFont::Text);
        Start = End;
    }
    return X;
}

void SCommandPalette::RunChosen()
{
    TResult<FString> Message = FString();
    if (FPalette::Run(Data, Editor, Message))
    {
        SUI::CloseDialog();
        SMenuList::Notify(Message);
    }
}
