#include "AnimationEditor/SetEditor/Widgets/WSequenceListWidget.h"

#include "AnimationEditor/SetEditor/Libraries/LSetEditorLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The menu of a sequence
static constexpr FStringView SequenceMenuId = "SetEditor.Sequence";

void WSequenceListWidget::Draw(FSetEditorData& Data, IEditorContext& Editor, FVector2 Size)
{
    LUILibrary::BeginRegion("SetEditor.List", Size, true);
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont("Sequences", EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetFieldHeight());
    if (LUILibrary::IconButton(EUIIcon::Plus, "Add Sequence"))
    {
        LSetEditorLibrary::AddSequence(Data, "New Sequence");
    }
    const TArray<FSetRow> Rows = LSetEditorLibrary::GetRows(Data, Editor);
    for (const FSetRow& Row : Rows)
    {
        DrawRow(Data, Row);
    }
    const int32 Free = LSetEditorLibrary::IsModel(Data) ? LSetEditorLibrary::FindFreeClips(Data, Editor).Num() : 0;
    if (Free > 0)
    {
        if (LUILibrary::Button(Free == 1 ? FString("Add 1 Clip") : FString::Format("Add {} Clips", Free), EUIButton::Secondary, EUIIcon::Plus))
        {
            LSetEditorLibrary::AddFreeClips(Data, Editor);
        }
        LUILibrary::Tooltip("Adds a sequence for each clip of the model that none plays yet");
    }
    else if (Rows.IsEmpty())
    {
        LUILibrary::TextWrapped("Drop a model with clips or flipbooks here. Each clip and each flipbook becomes a sequence.", EUITone::Muted);
    }
    DrawRest(Data, Editor);
    if (LUILibrary::BeginPopupMenu(SequenceMenuId))
    {
        const TArray<FMenuItem> Items = LSetEditorLibrary::BuildSequenceMenu(Data);
        WMenuListWidget::DrawAndRun(Items, [&Data, &Editor](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
        {
            LSetEditorLibrary::RunAction(Data, Editor, Item);
            return FString();
        });
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::EndRegion();
}

void WSequenceListWidget::DrawRest(FSetEditorData& Data, IEditorContext& Editor)
{
    const FVector2 Left = LUILibrary::GetAvailableSize();
    const WUICanvasWidget Rest("Rest", FVector2(Left.X, LMathLibrary::Max(Left.Y, LUILibrary::Scaled(24.0f))));
    const FUIDrop Drop = Rest.GetDrop(FEditorMenus::AssetDrag.GetText());
    if (Drop.bOver)
    {
        Rest.StrokeRect(FVector2::Zero(), Rest.GetSize(), LUILibrary::GetStyle().Colors.Accent, LUILibrary::Scaled(1.5f), LUILibrary::Scaled(3.0f));
        Rest.TextWrapped(FVector2(LUILibrary::Scaled(8.0f), LUILibrary::Scaled(6.0f)), Rest.GetSize().X - LUILibrary::Scaled(16.0f), "Drop to add a sequence", LUILibrary::GetStyle().Colors.TextMuted);
    }
    if (Drop.bDropped && !LSetEditorLibrary::AddDropped(Data, Editor, Drop.Payload))
    {
        LUILibrary::Notify(EUINotify::Warning, "Only flipbooks and models with clips become sequences.");
    }
    if (Rest.WasRightClicked())
    {
        Data.MenuChoice = FSetChoice();
        LUILibrary::OpenPopupMenu(SequenceMenuId);
    }
}

void WSequenceListWidget::DrawRow(FSetEditorData& Data, const FSetRow& Row)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const bool bHeader = Row.Sequence == nullptr;
    const WUICanvasWidget Canvas(FString::Format("{}.{}", bHeader ? "Category" : "Sequence", Row.Text), FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(22.0f)));
    const float Middle = Canvas.GetSize().Y * 0.5f;
    const float Words = LMathLibrary::Round(Middle - LUILibrary::GetLineHeight(EUIFont::Text) * 0.5f);
    const float Right = Canvas.GetSize().X - LUILibrary::Scaled(4.0f);
    if (bHeader)
    {
        const bool bFolded = Data.Folded.Contains(Row.Text);
        Canvas.Icon(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, FVector2(LUILibrary::Scaled(9.0f), Middle), LUILibrary::Scaled(12.0f), Colors.TextFaint);
        Canvas.TextInBox(FVector2(LUILibrary::Scaled(18.0f), Words), FVector2(Right, Canvas.GetSize().Y), Row.Text, Colors.TextMuted);
        if (Canvas.WasClicked() && bFolded)
        {
            Data.Folded.Remove(Row.Text);
        }
        else if (Canvas.WasClicked())
        {
            Data.Folded.Add(Row.Text);
        }
        return;
    }

    const bool bChosen = Data.Choice.Sequence == Row.Text;
    if (bChosen || Canvas.IsHovered())
    {
        Canvas.FillRect(FVector2::Zero(), Canvas.GetSize(), bChosen ? Colors.Accent.WithAlpha(60) : Colors.Hover, LUILibrary::Scaled(3.0f));
    }
    const float Left = LUILibrary::Scaled(Row.Sequence->Category.IsEmpty() ? 6.0f : 18.0f);
    Canvas.Icon(EUIIcon::Film, FVector2(Left + LUILibrary::Scaled(6.0f), Middle), LUILibrary::Scaled(12.0f), Row.bOwn ? Colors.TextMuted : Colors.TextFaint);
    const FString Count = Row.Sequence->Directions > 1 && !LSetEditorLibrary::IsModel(Data) ? FString::Format("{}", Row.Sequence->Directions) : FString();
    float Until = Right - LUILibrary::MeasureText(Count);
    Canvas.Text(FVector2(Until, Words), Count, Colors.TextFaint);
    if (!Row.Problem.IsEmpty())
    {
        Until -= LUILibrary::Scaled(14.0f);
        Canvas.Icon(EUIIcon::TriangleAlert, FVector2(Until + LUILibrary::Scaled(5.0f), Middle), LUILibrary::Scaled(12.0f), Colors.Warning);
    }
    Canvas.TextInBox(FVector2(Left + LUILibrary::Scaled(16.0f), Words), FVector2(Until - LUILibrary::Scaled(4.0f), Canvas.GetSize().Y), Row.Text.IsEmpty() ? FStringView("(no name)") : FStringView(Row.Text),
        Row.bOwn ? Colors.Text : Colors.TextFaint);
    if (Canvas.IsHovered())
    {
        LUILibrary::Tooltip(FString::Format("{}{}{}{}", Row.Text, Row.bOwn ? "" : "\nFrom the base", Row.Problem.IsEmpty() ? "" : "\n", Row.Problem));
    }
    if (Canvas.WasClicked() || Canvas.WasRightClicked())
    {
        FSetChoice Choice;
        Choice.Sequence = Row.Text;
        Choice.Direction = Data.Choice.Direction;
        Data.Next = Choice;
        Data.MenuChoice = MoveTemp(Choice);
    }
    if (Canvas.WasRightClicked())
    {
        LUILibrary::OpenPopupMenu(SequenceMenuId);
    }
}
