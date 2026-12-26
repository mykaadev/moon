#include "AnimationEditor/SetEditor/Widgets/WSetEditorWidget.h"

#include "AnimationEditor/SetEditor/Libraries/LSetEditorLibrary.h"
#include "AnimationEditor/SetEditor/Widgets/WSequenceListWidget.h"
#include "AnimationEditor/SetEditor/Widgets/WSetPicturesWidget.h"
#include "AnimationEditor/SetEditor/Widgets/WSetPreviewWidget.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Timeline/Libraries/LTimelinesLibrary.h"
#include "EditorFramework/Timeline/Widgets/WTimelineWidget.h"
#include "UI/Libraries/LUILibrary.h"

// The menu that adds notifies
static constexpr FStringView NotifyMenuId = "SetEditor.Notify";

// How high the timeline is, and how wide the list gets, in UI pixels
static constexpr float TimelineHeight = 148.0f;
static constexpr float LeastList = 130.0f;
static constexpr float MostList = 420.0f;

void WSetEditorWidget::Draw(FSetEditorData& Data, IEditorContext& Editor, FVector2 Size)
{
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::BeginRegion("SetEditor.Problem", Size);
        LUILibrary::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    const float Scale = LUILibrary::Scaled(1.0f);
    const FVector2 Gap = LUILibrary::GetItemSpacing();
    float List = LMathLibrary::Clamp(Data.ListWidth * Scale, LeastList * Scale, LMathLibrary::Max(Size.X * 0.4f, LeastList * Scale));
    LUILibrary::BeginGroup();
    WSequenceListWidget::Draw(Data, Editor, FVector2(List, Size.Y));
    LUILibrary::SameLine(0.0f);
    (void)LUILibrary::Splitter("SetEditor.ListWidth", List, LeastList * Scale, MostList * Scale, Size.Y);
    Data.ListWidth = List / Scale;
    LUILibrary::SameLine(0.0f);
    LUILibrary::BeginGroup();
    const float Width = Size.X - List - Gap.X;
    const float Timeline = LMathLibrary::Min(LUILibrary::Scaled(TimelineHeight), Size.Y * 0.35f);
    if (LSetEditorLibrary::IsModel(Data))
    {
        WSetPreviewWidget::Draw(Data, Editor, FVector2(Width, Size.Y - Timeline - Gap.Y));
    }
    else
    {
        const float Pictures = LMathLibrary::Min(WSetPicturesWidget::GetHeight(Data), Size.Y * 0.35f);
        WSetPreviewWidget::Draw(Data, Editor, FVector2(Width, Size.Y - Timeline - Pictures - Gap.Y * 2.0f));
        WSetPicturesWidget::Draw(Data, Editor, FVector2(Width, Pictures));
    }
    DrawTimeline(Data, Editor, FVector2(Width, Timeline));
    LUILibrary::EndGroup();
    LUILibrary::EndGroup();
    HandleKeys(Data, Editor);
}

void WSetEditorWidget::DrawTimeline(FSetEditorData& Data, IEditorContext& Editor, FVector2 Size)
{
    LUILibrary::BeginRegion("SetEditor.Timeline", Size, true);
    const FAnimationSequence* const Shown = LSetEditorLibrary::FindShown(Data);
    if (Shown == nullptr)
    {
        LUILibrary::EndRegion();
        return;
    }
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont("Notifies", EUIFont::Strong);
    LUILibrary::SameLine();
    if (LUILibrary::Button("Add Notify", EUIButton::Secondary, EUIIcon::Plus))
    {
        Data.MenuSpot = FTimelineSpot();
        Data.MenuSpot.Time = LMathLibrary::Min(LTimelinesLibrary::Snap(Data.Time, LSetEditorLibrary::GetStep(Data, Editor)), LSetEditorLibrary::GetLength(Data, Editor));
        LUILibrary::OpenPopupMenu(NotifyMenuId);
    }
    LUILibrary::Tooltip("Adds something that happens at the playhead: a sound, a box, a name for the code");

    const FTimelineView View = MakeTimeline(Data, Editor, *Shown);
    const FTimelineEvents Events = WTimelineWidget::Draw("SetEditor.Rows", LUILibrary::GetAvailableSize(), View, Data.Timeline);
    if (Events.Time.IsSet())
    {
        LSetEditorLibrary::GoTo(Data, Events.Time.GetValue());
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
        LSetEditorLibrary::MoveNotify(Data, Events.Changed.GetValue());
    }
    if (Events.Menu.IsSet() || Events.Added.IsSet())
    {
        Data.MenuSpot = Events.Menu.IsSet() ? Events.Menu.GetValue() : Events.Added.GetValue();
        LUILibrary::OpenPopupMenu(NotifyMenuId);
    }
    if (LUILibrary::BeginPopupMenu(NotifyMenuId))
    {
        const TArray<FMenuItem> Items = LSetEditorLibrary::BuildNotifyMenu(Data);
        WMenuListWidget::DrawAndRun(Items, [&Data, &Editor](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
        {
            LSetEditorLibrary::RunAction(Data, Editor, Item);
            return FString();
        });
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::EndRegion();
}

FTimelineView WSetEditorWidget::MakeTimeline(const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence)
{
    FTimelineView View;
    View.Length = LSetEditorLibrary::GetLength(Data, Editor);
    View.Step = LSetEditorLibrary::GetStep(Data, Editor);
    View.Time = LMathLibrary::Min(Data.Time, View.Length);
    int32 Rows = 2;
    const TArray<FKindEntry>& Types = LReflectionLibrary::GetKind<FAnimationNotify>().GetEntries();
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
        Item.Color = LTimelinesLibrary::GetTypeColor(Types.IndexOfByPredicate([Struct](const FKindEntry& Entry) { return Entry.Type->Struct == Struct; }));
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
        Rows = LMathLibrary::Max(Rows, Notify.Track + 2);
    }
    View.Tracks.SetNum(Rows);
    return View;
}

void WSetEditorWidget::HandleKeys(FSetEditorData& Data, IEditorContext& Editor)
{
    if (!LUILibrary::IsPanelFocused())
    {
        return;
    }
    for (const FStringView Key : {FStringView("Space"), FStringView("Left"), FStringView("Right"), FStringView("Ctrl D"), FStringView("Del")})
    {
        LUILibrary::HoldShortcut(Key);
    }
    if (LUILibrary::IsShortcutPressed("Space"))
    {
        LSetEditorLibrary::TogglePlay(Data, Editor);
    }
    if (LUILibrary::IsShortcutPressed("Left"))
    {
        LSetEditorLibrary::StepBy(Data, Editor, -1);
    }
    if (LUILibrary::IsShortcutPressed("Right"))
    {
        LSetEditorLibrary::StepBy(Data, Editor, 1);
    }
    if (LUILibrary::IsShortcutPressed("Ctrl D"))
    {
        LSetEditorLibrary::DuplicateChosen(Data);
    }
    if (LUILibrary::IsShortcutPressed("Del"))
    {
        LSetEditorLibrary::DeleteChosen(Data);
    }
}
