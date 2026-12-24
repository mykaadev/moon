#include "CommandBar/UI/SCommandBar.h"

#include "Application/MApplication.h"
#include "CommandBar/Library/FCommandBar.h"
#include "CommandBar/MCommandBarSource.h"
#include "Input/MInput.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The id of the open bar's dialog
static constexpr FStringView DialogId = "CommandBar";

SCommandBar::SCommandBar(MApplication& InApplication, TOptional<EKey> InToggleKey)
    : Application(InApplication)
    , ToggleKey(InToggleKey)
    , Lines(InApplication)
{
    Sources.Add(&Lines);
}

void SCommandBar::AddSource(MCommandBarSource& Source)
{
    Sources.Insert(&Source, Sources.Num() - 1);
    Data.bStale = true;
}

void SCommandBar::RemoveSource(MCommandBarSource& Source)
{
    Sources.Remove(&Source);
    Data.bStale = true;
}

void SCommandBar::SetCommands(MCommands* Commands, TFunction<FString(const FCommandDesc&)> WhyNot)
{
    Lines.SetCommands(Commands, MoveTemp(WhyNot));
    Data.bStale = true;
}

void SCommandBar::Open(FStringView Query)
{
    FCommandBar::RequestOpen(Data, Query);
}

void SCommandBar::Update()
{
    if (bKeyUsed && ToggleKey.IsSet() && Application.GetSubsystem<MInput>().WasKeyPressed(ToggleKey.GetValue()))
    {
        if (Data.bOpen)
        {
            FCommandBar::Close(Data, Application);
        }
        else
        {
            Open();
        }
    }
    const bool bWasOpen = Data.bOpen;
    FCommandBar::Update(Data, Application);
    bOpenDialog = bOpenDialog || (Data.bOpen && !bWasOpen);
    if (bDrawnInPlace)
    {
        return;
    }
    if (Data.bOpen || bDialogShown)
    {
        DrawOpen({});
        return;
    }
    const float MessageWidth = FMath::Min(SUI::Scaled(OpenWidth), SUI::GetWorkSize().X);
    DrawMessage(FVector2(SUI::GetWorkPosition().X + (SUI::GetWorkSize().X - MessageWidth) * 0.5f, SUI::GetWorkPosition().Y + SUI::Scaled(40.0f)), MessageWidth);
}

void SCommandBar::DrawField(float FieldWidth)
{
    // A field-like button with its key at the end; the open bar covers it and drops below
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("CommandBar.Field", FVector2(FieldWidth, SUI::GetFieldHeight() - SUI::Scaled(2.0f)));
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Canvas.IsHovered() ? Colors.Hover : Colors.Field, SUI::Scaled(3.0f));
    Canvas.StrokeRect(FVector2(0.0f, 0.0f), Size, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    Canvas.Text(FVector2(SUI::Scaled(7.0f), TextTop), FString::Format("{}  Search or run\xE2\x80\xA6", SUI::IconText(EUIIcon::Search)), Colors.TextFaint);
    const FStringView Key = GetKeyName();
    if (!Key.IsEmpty())
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        const float KeyWidth = SUI::MeasureText(Key, EUIFont::MonoSmall);
        Canvas.Text(FVector2(Size.X - KeyWidth - SUI::Scaled(7.0f), (Size.Y - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f), Key, Colors.TextFaint);
    }
    if (Canvas.WasClicked())
    {
        Open();
    }
    SUI::Tooltip(Key.IsEmpty() ? FString("Search or Run\n> commands \xC2\xB7 / assets \xC2\xB7 @ entities")
                               : FString::Format("Search or Run ({})\n> commands \xC2\xB7 / assets \xC2\xB7 @ entities", Key));
    if (Data.bOpen || bDialogShown)
    {
        DrawOpen(Canvas.GetOrigin() + FVector2(Size.X, -SUI::Scaled(4.0f)));
        return;
    }
    const float MessageWidth = SUI::Scaled(OpenWidth);
    DrawMessage(Canvas.GetOrigin() + FVector2(Size.X - MessageWidth, Size.Y + SUI::Scaled(4.0f)), MessageWidth);
}

void SCommandBar::DrawOpen(TOptional<FVector2> At)
{
    if (bOpenDialog)
    {
        SUI::OpenConfirm(DialogId);
        bOpenDialog = false;
    }
    bDialogShown = At.IsSet() ? SUI::BeginTopDialog(DialogId, At.GetValue(), FVector2(1.0f, 0.0f)) : SUI::BeginTopDialog(DialogId);
    if (!bDialogShown)
    {
        // A click beside it closed it
        FCommandBar::Close(Data, Application);
        return;
    }
    if (!Data.bOpen)
    {
        SUI::CloseDialog();
        SUI::EndDialog();
        return;
    }
    const EUIFieldEvent Event = DrawSearch();
    const bool bClicked = DrawItems();
    bool bClose = false;
    if (bClicked || Event == EUIFieldEvent::Submitted)
    {
        bClose = FCommandBar::Run(Data, GetSources(), Lines.GetCommands());
    }
    else if (Event == EUIFieldEvent::Cancelled)
    {
        bClose = FCommandBar::GoBack(Data);
    }
    else if (SUI::IsShortcutPressed("Ctrl B", true))
    {
        bClose = FCommandBar::Browse(Data, GetSources());
    }
    if (bClose)
    {
        SUI::CloseDialog();
        FCommandBar::Close(Data, Application);
    }
    SUI::EndDialog();
}

EUIFieldEvent SCommandBar::DrawSearch()
{
    SUI::Indent(12.0f);
    SUI::AlignToFields();
    SUI::Icon(EUIIcon::Search, EUITone::Faint);
    SUI::SameLine(8.0f);

    // The scope sits at the end of the field
    const FString Scope = FCommandBar::GetScope(Data, GetSources());
    const float ScopeWidth = Scope.IsEmpty() ? 0.0f : SUI::MeasureText(Scope, EUIFont::Small) + SUI::Scaled(8.0f);
    SUI::SetNextWidth(SUI::Scaled(OpenWidth - 52.0f) - ScopeWidth);
    const FString Before = Data.Query;
    FString Query = Before;
    const EUIFieldEvent Event = SUI::CommandField("CommandBar.Search", Query, "Search or run\xE2\x80\xA6", FCommandBar::TakeFocus(Data),
        [this](EUIFieldKey Key)
    {
        return FCommandBar::OnKey(Data, GetSources(), Key);
    }, EUIFont::Text);
    SUI::Tooltip("> commands \xC2\xB7 / assets \xC2\xB7 @ entities\nTab fills in the chosen row; \xE2\x86\x91 in an empty search brings back the last line.");

    // Escape puts the field's first text back, which is not a search; the key that opens the bar types nothing
    const FStringView Key = GetKeyName();
    if (Event != EUIFieldEvent::Cancelled && Query != Before && !(Key.Len() == 1 && Query.View().EndsWith(Key)))
    {
        FCommandBar::SetQuery(Data, Query);
    }
    if (!Scope.IsEmpty())
    {
        SUI::SameLine(8.0f);
        SUI::TextInFont(Scope, EUIFont::Small, EUITone::Faint);
    }
    SUI::Unindent(12.0f);
    return Event;
}

bool SCommandBar::DrawItems()
{
    const TArray<FCommandBarItem>& Items = FCommandBar::GetItems(Data, GetSources());
    const bool bMoved = FCommandBar::TakeMoved(Data);
    const float Step = SUI::Scaled(RowHeight) + SUI::GetItemSpacing().Y;
    int32 Count = FMath::Max(Items.Num(), 1);
    for (const FCommandBarItem& Item : Items)
    {
        Count += Item.Head.IsEmpty() ? 0 : 1;
    }
    const float Height = FMath::Min(Step * static_cast<float>(Count) + SUI::Scaled(10.0f), SUI::Scaled(MaxListHeight));
    bool bClicked = false;
    SUI::BeginPanel("CommandBar.List", FVector2(SUI::Scaled(OpenWidth), Height), EUISurface::Panel, false);
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        if (!Items[Index].Head.IsEmpty())
        {
            SUI::AlignToFields();
            SUI::SectionLabel(Items[Index].Head);
        }
        bClicked = DrawItem(Items[Index], Index) || bClicked;
        if (bMoved && Index == Data.Chosen)
        {
            SUI::KeepLastVisible();
        }
    }
    if (Items.IsEmpty())
    {
        SUI::AlignToFields();
        SUI::Text(Data.Query.IsEmpty() ? FString("Type to search.") : FString::Format("No match for \"{}\".", Data.Query), EUITone::Faint);
    }
    SUI::EndPanel();
    return bClicked;
}

bool SCommandBar::DrawItem(const FCommandBarItem& Item, int32 Index)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas(FString::Format("CommandBar.{}", Index), FVector2(SUI::GetAvailableSize().X, SUI::Scaled(RowHeight)));
    const FVector2 Size = Canvas.GetSize();
    if (Canvas.IsHovered() && Canvas.HasMouseMoved())
    {
        Data.Chosen = Index;
    }
    if (Index == Data.Chosen)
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

float SCommandBar::DrawName(const SUICanvas& Canvas, const FCommandBarItem& Item, float X, float Right, float Top)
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

void SCommandBar::DrawMessage(FVector2 Position, float MessageWidth)
{
    const FStringView Message = FCommandBar::GetMessage(Data);
    if (Message.IsEmpty())
    {
        return;
    }
    SUI::BeginOverlay("CommandBar.Message", Position, FVector2(MessageWidth, 0.0f), EUIOverlay::Corner, false);
    SUI::TextWrapped(Message, Data.bMessageFailed ? EUITone::Error : EUITone::Muted);
    SUI::EndOverlay();
}

FStringView SCommandBar::GetKeyName() const
{
    return bKeyUsed && ToggleKey.IsSet() ? MInput::GetKeyName(ToggleKey.GetValue()) : FStringView();
}
