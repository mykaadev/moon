#include "Application/CommandBar/Widgets/WCommandBarWidget.h"

#include "Application/CommandBar/Libraries/LCommandBarLibrary.h"
#include "Application/CommandBar/Objects/MCommandBarSource.h"
#include "Application/Objects/MApplication.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The id of the open bar's dialog
static constexpr FStringView DialogId = "CommandBar";

WCommandBarWidget::WCommandBarWidget(MApplication& InApplication, TOptional<EKey> InToggleKey)
    : Application(InApplication)
    , ToggleKey(InToggleKey)
    , Lines(InApplication)
{
    Sources.Add(&Lines);
}

void WCommandBarWidget::AddSource(MCommandBarSource& Source)
{
    Sources.Insert(&Source, Sources.Num() - 1);
    Data.bStale = true;
}

void WCommandBarWidget::RemoveSource(MCommandBarSource& Source)
{
    Sources.Remove(&Source);
    Data.bStale = true;
}

void WCommandBarWidget::SetCommands(MCommandRegistry* Commands, TFunction<FString(const FCommandDesc&)> WhyNot)
{
    Lines.SetCommands(Commands, MoveTemp(WhyNot));
    Data.bStale = true;
}

void WCommandBarWidget::Open(FStringView Query)
{
    LCommandBarLibrary::RequestOpen(Data, Query);
}

void WCommandBarWidget::Update()
{
    if (bKeyUsed && ToggleKey.IsSet() && Application.GetSubsystem<SInputSubsystem>().WasKeyPressed(ToggleKey.GetValue()))
    {
        if (Data.bOpen)
        {
            LCommandBarLibrary::Close(Data, Application);
        }
        else
        {
            Open();
        }
    }
    const bool bWasOpen = Data.bOpen;
    LCommandBarLibrary::Update(Data, Application);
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
    const float MessageWidth = LMathLibrary::Min(LUILibrary::Scaled(OpenWidth), LUILibrary::GetWorkSize().X);
    DrawMessage(FVector2(LUILibrary::GetWorkPosition().X + (LUILibrary::GetWorkSize().X - MessageWidth) * 0.5f, LUILibrary::GetWorkPosition().Y + LUILibrary::Scaled(40.0f)), MessageWidth);
}

void WCommandBarWidget::DrawField(float FieldWidth)
{
    // A field-like button with its key at the end; the open bar covers it and drops below
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Canvas("CommandBar.Field", FVector2(FieldWidth, LUILibrary::GetFieldHeight() - LUILibrary::Scaled(2.0f)));
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Canvas.IsHovered() ? Colors.Hover : Colors.Field, LUILibrary::Scaled(3.0f));
    Canvas.StrokeRect(FVector2(0.0f, 0.0f), Size, Colors.ControlLine, 1.0f, LUILibrary::Scaled(3.0f));
    const float TextTop = (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f;
    Canvas.Text(FVector2(LUILibrary::Scaled(7.0f), TextTop), FString::Format("{}  Search or run\xE2\x80\xA6", LUILibrary::IconText(EUIIcon::Search)), Colors.TextFaint);
    const FStringView Key = GetKeyName();
    if (!Key.IsEmpty())
    {
        const MUIFontScope Font(EUIFont::MonoSmall);
        const float KeyWidth = LUILibrary::MeasureText(Key, EUIFont::MonoSmall);
        Canvas.Text(FVector2(Size.X - KeyWidth - LUILibrary::Scaled(7.0f), (Size.Y - LUILibrary::GetLineHeight(EUIFont::MonoSmall)) * 0.5f), Key, Colors.TextFaint);
    }
    if (Canvas.WasClicked())
    {
        Open();
    }
    LUILibrary::Tooltip(Key.IsEmpty() ? FString("Search or Run\n> commands \xC2\xB7 / assets \xC2\xB7 @ entities")
                               : FString::Format("Search or Run ({})\n> commands \xC2\xB7 / assets \xC2\xB7 @ entities", Key));
    if (Data.bOpen || bDialogShown)
    {
        DrawOpen(Canvas.GetOrigin() + FVector2(Size.X, -LUILibrary::Scaled(4.0f)));
        return;
    }
    const float MessageWidth = LUILibrary::Scaled(OpenWidth);
    DrawMessage(Canvas.GetOrigin() + FVector2(Size.X - MessageWidth, Size.Y + LUILibrary::Scaled(4.0f)), MessageWidth);
}

void WCommandBarWidget::DrawOpen(TOptional<FVector2> At)
{
    if (bOpenDialog)
    {
        LUILibrary::OpenConfirm(DialogId);
        bOpenDialog = false;
    }
    bDialogShown = At.IsSet() ? LUILibrary::BeginTopDialog(DialogId, At.GetValue(), FVector2(1.0f, 0.0f)) : LUILibrary::BeginTopDialog(DialogId);
    if (!bDialogShown)
    {
        // A click beside it closed it
        LCommandBarLibrary::Close(Data, Application);
        return;
    }
    if (!Data.bOpen)
    {
        LUILibrary::CloseDialog();
        LUILibrary::EndDialog();
        return;
    }
    const EUIFieldEvent Event = DrawSearch();
    const bool bClicked = DrawItems();
    bool bClose = false;
    if (bClicked || Event == EUIFieldEvent::Submitted)
    {
        bClose = LCommandBarLibrary::Run(Data, GetSources(), Lines.GetCommands());
    }
    else if (Event == EUIFieldEvent::Cancelled)
    {
        bClose = LCommandBarLibrary::GoBack(Data);
    }
    else if (LUILibrary::IsShortcutPressed("Ctrl B", true))
    {
        bClose = LCommandBarLibrary::Browse(Data, GetSources());
    }
    if (bClose)
    {
        LUILibrary::CloseDialog();
        LCommandBarLibrary::Close(Data, Application);
    }
    LUILibrary::EndDialog();
}

EUIFieldEvent WCommandBarWidget::DrawSearch()
{
    LUILibrary::Indent(12.0f);
    LUILibrary::AlignToFields();
    LUILibrary::Icon(EUIIcon::Search, EUITone::Faint);
    LUILibrary::SameLine(8.0f);

    // The scope sits at the end of the field
    const FString Scope = LCommandBarLibrary::GetScope(Data, GetSources());
    const float ScopeWidth = Scope.IsEmpty() ? 0.0f : LUILibrary::MeasureText(Scope, EUIFont::Small) + LUILibrary::Scaled(8.0f);
    LUILibrary::SetNextWidth(LUILibrary::Scaled(OpenWidth - 52.0f) - ScopeWidth);
    const FString Before = Data.Query;
    FString Query = Before;
    const EUIFieldEvent Event = LUILibrary::CommandField("CommandBar.Search", Query, "Search or run\xE2\x80\xA6", LCommandBarLibrary::TakeFocus(Data),
        [this](EUIFieldKey Key)
    {
        return LCommandBarLibrary::OnKey(Data, GetSources(), Key);
    }, EUIFont::Text);
    LUILibrary::Tooltip("> commands \xC2\xB7 / assets \xC2\xB7 @ entities\nTab fills in the chosen row; \xE2\x86\x91 in an empty search brings back the last line.");

    // Escape puts the field's first text back, which is not a search; the key that opens the bar types nothing
    const FStringView Key = GetKeyName();
    if (Event != EUIFieldEvent::Cancelled && Query != Before && !(Key.Len() == 1 && Query.View().EndsWith(Key)))
    {
        LCommandBarLibrary::SetQuery(Data, Query);
    }
    if (!Scope.IsEmpty())
    {
        LUILibrary::SameLine(8.0f);
        LUILibrary::TextInFont(Scope, EUIFont::Small, EUITone::Faint);
    }
    LUILibrary::Unindent(12.0f);
    return Event;
}

bool WCommandBarWidget::DrawItems()
{
    const TArray<FCommandBarItem>& Items = LCommandBarLibrary::GetItems(Data, GetSources());
    const bool bMoved = LCommandBarLibrary::TakeMoved(Data);
    const float Step = LUILibrary::Scaled(RowHeight) + LUILibrary::GetItemSpacing().Y;
    int32 Count = LMathLibrary::Max(Items.Num(), 1);
    for (const FCommandBarItem& Item : Items)
    {
        Count += Item.Head.IsEmpty() ? 0 : 1;
    }
    const float Height = LMathLibrary::Min(Step * static_cast<float>(Count) + LUILibrary::Scaled(10.0f), LUILibrary::Scaled(MaxListHeight));
    bool bClicked = false;
    LUILibrary::BeginPanel("CommandBar.List", FVector2(LUILibrary::Scaled(OpenWidth), Height), EUISurface::Panel, false);
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        if (!Items[Index].Head.IsEmpty())
        {
            LUILibrary::AlignToFields();
            LUILibrary::SectionLabel(Items[Index].Head);
        }
        bClicked = DrawItem(Items[Index], Index) || bClicked;
        if (bMoved && Index == Data.Chosen)
        {
            LUILibrary::KeepLastVisible();
        }
    }
    if (Items.IsEmpty())
    {
        LUILibrary::AlignToFields();
        LUILibrary::Text(Data.Query.IsEmpty() ? FString("Type to search.") : FString::Format("No match for \"{}\".", Data.Query), EUITone::Faint);
    }
    LUILibrary::EndPanel();
    return bClicked;
}

bool WCommandBarWidget::DrawItem(const FCommandBarItem& Item, int32 Index)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Canvas(FString::Format("CommandBar.{}", Index), FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(RowHeight)));
    const FVector2 Size = Canvas.GetSize();
    if (Canvas.IsHovered() && Canvas.HasMouseMoved())
    {
        Data.Chosen = Index;
    }
    if (Index == Data.Chosen)
    {
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Accent.WithAlpha(41), LUILibrary::Scaled(3.0f));
    }
    else if (Index % 2 == 1)
    {
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.RowAlt);
    }
    if (Item.bUnsaved)
    {
        Canvas.FillCircle(FVector2(LUILibrary::Scaled(5.0f), Size.Y * 0.5f), LUILibrary::Scaled(2.5f), Colors.Accent);
    }
    const bool bOff = !Item.Reason.IsEmpty();
    Canvas.Icon(Item.Icon, FVector2(LUILibrary::Scaled(19.0f), Size.Y * 0.5f), LUILibrary::Scaled(14.0f), bOff ? Colors.TextQuiet : Item.IconColor);

    // The keys at the end, then the name and where it is
    float Right = Size.X - LUILibrary::Scaled(8.0f);
    if (!Item.Key.IsEmpty())
    {
        const MUIFontScope Font(EUIFont::MonoSmall);
        const float KeyWidth = LUILibrary::MeasureText(Item.Key, EUIFont::MonoSmall);
        Canvas.Text(FVector2(Right - KeyWidth, (Size.Y - LUILibrary::GetLineHeight(EUIFont::MonoSmall)) * 0.5f), Item.Key, Colors.TextMuted);
        Right -= KeyWidth + LUILibrary::Scaled(10.0f);
    }
    const float NameEnd = DrawName(Canvas, Item, LUILibrary::Scaled(32.0f), Right, (Size.Y - LUILibrary::GetLineHeight(EUIFont::Text)) * 0.5f);
    const float ContextStart = NameEnd + LUILibrary::Scaled(8.0f);
    if (ContextStart < Right)
    {
        const MUIFontScope Font(EUIFont::Small);
        const float Line = LUILibrary::GetLineHeight(EUIFont::Small);
        Canvas.TextInBox(FVector2(ContextStart, (Size.Y - Line) * 0.5f), FVector2(Right, (Size.Y + Line) * 0.5f), Item.Context, Colors.TextFaint);
    }
    const FString& Tip = bOff ? Item.Reason : Item.Tip;
    LUILibrary::Tooltip(Tip.IsEmpty() ? Item.Name : FString::Format("{}\n{}", Item.Name, Tip));
    return Canvas.WasClicked();
}

float WCommandBarWidget::DrawName(const WUICanvasWidget& Canvas, const FCommandBarItem& Item, float X, float Right, float Top)
{
    // Runs of letters that match and that do not
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FColor Plain = Item.Reason.IsEmpty() ? Colors.Text : Colors.TextFaint;
    const float Bottom = Top + LUILibrary::GetLineHeight(EUIFont::Text);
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
        X += LUILibrary::MeasureText(Part, EUIFont::Text);
        Start = End;
    }
    return X;
}

void WCommandBarWidget::DrawMessage(FVector2 Position, float MessageWidth)
{
    const FStringView Message = LCommandBarLibrary::GetMessage(Data);
    if (Message.IsEmpty())
    {
        return;
    }
    LUILibrary::BeginOverlay("CommandBar.Message", Position, FVector2(MessageWidth, 0.0f), EUIOverlay::Corner, false);
    LUILibrary::TextWrapped(Message, Data.bMessageFailed ? EUITone::Error : EUITone::Muted);
    LUILibrary::EndOverlay();
}

FStringView WCommandBarWidget::GetKeyName() const
{
    return bKeyUsed && ToggleKey.IsSet() ? SInputSubsystem::GetKeyName(ToggleKey.GetValue()) : FStringView();
}
