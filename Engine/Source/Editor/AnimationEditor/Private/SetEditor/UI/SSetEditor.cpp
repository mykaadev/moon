#include "SetEditor/UI/SSetEditor.h"

#include "EditorContext/MEditorContext.h"
#include "Menus/UI/SMenuList.h"
#include "Reflection/Library/FReflection.h"
#include "SetEditor/Library/FSetEditor.h"
#include "SetEditor/UI/SSequenceList.h"
#include "SetEditor/UI/SSetPictures.h"
#include "SetEditor/UI/SSetPreview.h"
#include "Timeline/Library/FTimelines.h"
#include "Timeline/UI/STimeline.h"
#include "UI/Widgets/SUI.h"

// The menu that adds notifies
static constexpr FStringView NotifyMenuId = "SetEditor.Notify";

// How high the timeline is, and how wide the list gets, in UI pixels
static constexpr float TimelineHeight = 148.0f;
static constexpr float LeastList = 130.0f;
static constexpr float MostList = 420.0f;

void SSetEditor::Draw(FSetEditorData& Data, MEditorContext& Editor, FVector2 Size)
{
    if (!Data.Problem.IsEmpty())
    {
        SUI::BeginRegion("SetEditor.Problem", Size);
        SUI::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        SUI::EndRegion();
        return;
    }
    const float Scale = SUI::Scaled(1.0f);
    const FVector2 Gap = SUI::GetItemSpacing();
    float List = FMath::Clamp(Data.ListWidth * Scale, LeastList * Scale, FMath::Max(Size.X * 0.4f, LeastList * Scale));
    SUI::BeginGroup();
    SSequenceList::Draw(Data, Editor, FVector2(List, Size.Y));
    SUI::SameLine(0.0f);
    (void)SUI::Splitter("SetEditor.ListWidth", List, LeastList * Scale, MostList * Scale, Size.Y);
    Data.ListWidth = List / Scale;
    SUI::SameLine(0.0f);
    SUI::BeginGroup();
    const float Width = Size.X - List - Gap.X;
    const float Timeline = FMath::Min(SUI::Scaled(TimelineHeight), Size.Y * 0.35f);
    if (FSetEditor::IsModel(Data))
    {
        SSetPreview::Draw(Data, Editor, FVector2(Width, Size.Y - Timeline - Gap.Y));
    }
    else
    {
        const float Pictures = FMath::Min(SSetPictures::GetHeight(Data), Size.Y * 0.35f);
        SSetPreview::Draw(Data, Editor, FVector2(Width, Size.Y - Timeline - Pictures - Gap.Y * 2.0f));
        SSetPictures::Draw(Data, Editor, FVector2(Width, Pictures));
    }
    DrawTimeline(Data, Editor, FVector2(Width, Timeline));
    SUI::EndGroup();
    SUI::EndGroup();
    HandleKeys(Data, Editor);
}

void SSetEditor::DrawTimeline(FSetEditorData& Data, MEditorContext& Editor, FVector2 Size)
{
    SUI::BeginRegion("SetEditor.Timeline", Size, true);
    const FAnimationSequence* const Shown = FSetEditor::FindShown(Data);
    if (Shown == nullptr)
    {
        SUI::EndRegion();
        return;
    }
    SUI::AlignToFields();
    SUI::TextInFont("Notifies", EUIFont::Strong);
    SUI::SameLine();
    if (SUI::Button("Add Notify", EUIButton::Secondary, EUIIcon::Plus))
    {
        Data.MenuSpot = FTimelineSpot();
        Data.MenuSpot.Time = FMath::Min(FTimelines::Snap(Data.Time, FSetEditor::GetStep(Data, Editor)), FSetEditor::GetLength(Data, Editor));
        SUI::OpenPopupMenu(NotifyMenuId);
    }
    SUI::Tooltip("Adds something that happens at the playhead: a sound, a box, a name for the code");

    const FTimelineView View = MakeTimeline(Data, Editor, *Shown);
    const FTimelineEvents Events = STimeline::Draw("SetEditor.Rows", SUI::GetAvailableSize(), View, Data.Timeline);
    if (Events.Time.IsSet())
    {
        FSetEditor::GoTo(Data, Events.Time.GetValue());
    }
    if (Events.Chosen.IsSet())
    {
        FSetChoice Choice = Data.Choice;
        Choice.Part = Events.Chosen.GetValue() != IndexNone ? ESetPart::Notify : ESetPart::Sequence;
        Choice.Notify = Events.Chosen.GetValue();
        Data.Next = MoveTemp(Choice);
    }
    if (Events.Changed.IsSet())
    {
        FSetEditor::MoveNotify(Data, Events.Changed.GetValue());
    }
    if (Events.Menu.IsSet() || Events.Added.IsSet())
    {
        Data.MenuSpot = Events.Menu.IsSet() ? Events.Menu.GetValue() : Events.Added.GetValue();
        SUI::OpenPopupMenu(NotifyMenuId);
    }
    if (SUI::BeginPopupMenu(NotifyMenuId))
    {
        const TArray<FMenuItem> Items = FSetEditor::BuildNotifyMenu(Data);
        SMenuList::DrawAndRun(Items, [&Data, &Editor](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
        {
            FSetEditor::RunAction(Data, Editor, Item);
            return FString();
        });
        SUI::EndPopupMenu();
    }
    SUI::EndRegion();
}

FTimelineView SSetEditor::MakeTimeline(const FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence)
{
    FTimelineView View;
    View.Length = FSetEditor::GetLength(Data, Editor);
    View.Step = FSetEditor::GetStep(Data, Editor);
    View.Time = FMath::Min(Data.Time, View.Length);
    int32 Rows = 2;
    const TArray<FKindEntry>& Types = FReflection::GetKind<FAnimationNotify>().GetEntries();
    for (int32 Index = 0; Index < Sequence.Notifies.Num(); ++Index)
    {
        const FSequenceNotify& Notify = Sequence.Notifies[Index];
        FTimelineItem& Item = View.Items.Emplace();
        Item.Id = Index;
        Item.Track = Notify.Track;
        Item.Start = Notify.Start;
        Item.Length = Notify.Length;
        Item.bChosen = Data.Choice.Part == ESetPart::Notify && Data.Choice.Notify == Index;
        const FStructInfo* const Struct = Notify.Value.GetStruct();
        Item.Color = FTimelines::GetTypeColor(Types.IndexOfByPredicate([Struct](const FKindEntry& Entry) { return Entry.Type->Struct == Struct; }));
        if (const FAnimationNotify* const Value = Notify.Value.Get())
        {
            Item.Text = Value->GetText();
            Item.Problem = Value->FindProblem();
        }
        if (Item.Text.IsEmpty())
        {
            Item.Text = Struct != nullptr ? Struct->DisplayName : FString("Nothing");
        }

        // A free row stays below the last one
        Rows = FMath::Max(Rows, Notify.Track + 2);
    }
    View.Tracks.SetNum(Rows);
    return View;
}

void SSetEditor::HandleKeys(FSetEditorData& Data, MEditorContext& Editor)
{
    if (!SUI::IsPanelFocused())
    {
        return;
    }
    for (const FStringView Key : {FStringView("Space"), FStringView("Left"), FStringView("Right"), FStringView("Ctrl D"), FStringView("Del")})
    {
        SUI::HoldShortcut(Key);
    }
    if (SUI::IsShortcutPressed("Space"))
    {
        FSetEditor::TogglePlay(Data, Editor);
    }
    if (SUI::IsShortcutPressed("Left"))
    {
        FSetEditor::StepBy(Data, Editor, -1);
    }
    if (SUI::IsShortcutPressed("Right"))
    {
        FSetEditor::StepBy(Data, Editor, 1);
    }
    if (SUI::IsShortcutPressed("Ctrl D"))
    {
        FSetEditor::DuplicateChosen(Data);
    }
    if (SUI::IsShortcutPressed("Del"))
    {
        FSetEditor::DeleteChosen(Data);
    }
}
