#include "SetEditor/UI/SSequenceList.h"

#include "EditorContext/MEditorContext.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "SetEditor/Library/FSetEditor.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The menu of a sequence
static constexpr FStringView SequenceMenuId = "SetEditor.Sequence";

void SSequenceList::Draw(FSetEditorData& Data, MEditorContext& Editor, FVector2 Size)
{
    SUI::BeginRegion("SetEditor.List", Size, true);
    SUI::AlignToFields();
    SUI::TextInFont("Sequences", EUIFont::Strong);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight());
    if (SUI::IconButton(EUIIcon::Plus, "Add Sequence"))
    {
        FSetEditor::AddSequence(Data, "New Sequence");
    }
    const TArray<FSetRow> Rows = FSetEditor::GetRows(Data, Editor);
    for (const FSetRow& Row : Rows)
    {
        DrawRow(Data, Row);
    }
    const int32 Free = FSetEditor::IsModel(Data) ? FSetEditor::FindFreeClips(Data, Editor).Num() : 0;
    if (Free > 0)
    {
        if (SUI::Button(Free == 1 ? FString("Add 1 Clip") : FString::Format("Add {} Clips", Free), EUIButton::Secondary, EUIIcon::Plus))
        {
            FSetEditor::AddFreeClips(Data, Editor);
        }
        SUI::Tooltip("Adds a sequence for each clip of the model that none plays yet");
    }
    else if (Rows.IsEmpty())
    {
        SUI::TextWrapped("Drop a model with clips or flipbooks here. Each clip and each flipbook becomes a sequence.", EUITone::Muted);
    }
    DrawRest(Data, Editor);
    if (SUI::BeginPopupMenu(SequenceMenuId))
    {
        const TArray<FMenuItem> Items = FSetEditor::BuildSequenceMenu(Data);
        SMenuList::DrawAndRun(Items, [&Data, &Editor](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
        {
            FSetEditor::RunAction(Data, Editor, Item);
            return FString();
        });
        SUI::EndPopupMenu();
    }
    SUI::EndRegion();
}

void SSequenceList::DrawRest(FSetEditorData& Data, MEditorContext& Editor)
{
    const FVector2 Left = SUI::GetAvailableSize();
    const SUICanvas Rest("Rest", FVector2(Left.X, FMath::Max(Left.Y, SUI::Scaled(24.0f))));
    const FUIDrop Drop = Rest.GetDrop(FEditorMenus::AssetDrag.GetText());
    if (Drop.bOver)
    {
        Rest.StrokeRect(FVector2::Zero(), Rest.GetSize(), SUI::GetStyle().Colors.Accent, SUI::Scaled(1.5f), SUI::Scaled(3.0f));
        Rest.TextWrapped(FVector2(SUI::Scaled(8.0f), SUI::Scaled(6.0f)), Rest.GetSize().X - SUI::Scaled(16.0f), "Drop to add a sequence", SUI::GetStyle().Colors.TextMuted);
    }
    if (Drop.bDropped && !FSetEditor::AddDropped(Data, Editor, Drop.Payload))
    {
        SUI::Notify(EUINotify::Warning, "Only flipbooks and models with clips become sequences.");
    }
    if (Rest.WasRightClicked())
    {
        Data.MenuChoice = FSetChoice();
        SUI::OpenPopupMenu(SequenceMenuId);
    }
}

void SSequenceList::DrawRow(FSetEditorData& Data, const FSetRow& Row)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const bool bHeader = Row.Sequence == nullptr;
    const SUICanvas Canvas(FString::Format("{}.{}", bHeader ? "Category" : "Sequence", Row.Text), FVector2(SUI::GetAvailableSize().X, SUI::Scaled(22.0f)));
    const float Middle = Canvas.GetSize().Y * 0.5f;
    const float Words = FMath::Round(Middle - SUI::GetLineHeight(EUIFont::Text) * 0.5f);
    const float Right = Canvas.GetSize().X - SUI::Scaled(4.0f);
    if (bHeader)
    {
        const bool bFolded = Data.Folded.Contains(Row.Text);
        Canvas.Icon(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, FVector2(SUI::Scaled(9.0f), Middle), SUI::Scaled(12.0f), Colors.TextFaint);
        Canvas.TextInBox(FVector2(SUI::Scaled(18.0f), Words), FVector2(Right, Canvas.GetSize().Y), Row.Text, Colors.TextMuted);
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
        Canvas.FillRect(FVector2::Zero(), Canvas.GetSize(), bChosen ? Colors.Accent.WithAlpha(60) : Colors.Hover, SUI::Scaled(3.0f));
    }
    const float Left = SUI::Scaled(Row.Sequence->Category.IsEmpty() ? 6.0f : 18.0f);
    Canvas.Icon(EUIIcon::Film, FVector2(Left + SUI::Scaled(6.0f), Middle), SUI::Scaled(12.0f), Row.bOwn ? Colors.TextMuted : Colors.TextFaint);
    const FString Count = Row.Sequence->Directions > 1 && !FSetEditor::IsModel(Data) ? FString::Format("{}", Row.Sequence->Directions) : FString();
    float Until = Right - SUI::MeasureText(Count);
    Canvas.Text(FVector2(Until, Words), Count, Colors.TextFaint);
    if (!Row.Problem.IsEmpty())
    {
        Until -= SUI::Scaled(14.0f);
        Canvas.Icon(EUIIcon::TriangleAlert, FVector2(Until + SUI::Scaled(5.0f), Middle), SUI::Scaled(12.0f), Colors.Warning);
    }
    Canvas.TextInBox(FVector2(Left + SUI::Scaled(16.0f), Words), FVector2(Until - SUI::Scaled(4.0f), Canvas.GetSize().Y), Row.Text.IsEmpty() ? FStringView("(no name)") : FStringView(Row.Text),
        Row.bOwn ? Colors.Text : Colors.TextFaint);
    if (Canvas.IsHovered())
    {
        SUI::Tooltip(FString::Format("{}{}{}{}", Row.Text, Row.bOwn ? "" : "\nFrom the base", Row.Problem.IsEmpty() ? "" : "\n", Row.Problem));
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
        SUI::OpenPopupMenu(SequenceMenuId);
    }
}
