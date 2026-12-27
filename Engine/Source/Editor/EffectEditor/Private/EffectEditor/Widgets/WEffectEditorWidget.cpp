#include "EffectEditor/Widgets/WEffectEditorWidget.h"

#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Timeline/Libraries/LTimelinesLibrary.h"
#include "EditorFramework/Timeline/Widgets/WTimelineWidget.h"
#include "EffectEditor/Libraries/LEffectEditorLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The menus of the window
static constexpr FStringView AddMenuId = "EffectEditor.Add";
static constexpr FStringView EmitterMenuId = "EffectEditor.Emitter";

// How high the timeline is without its rows, and a row, in UI pixels
static constexpr float TimelineRest = 84.0f;
static constexpr float TimelineRow = 24.0f;

// How wide the field of the floor is, in UI pixels
static constexpr float FloorWidth = 84.0f;

// How much longer than the effect its timeline is
static constexpr float TimelineRoom = 1.25f;

// The time that bars of the timeline snap to, in seconds
static constexpr float SnapStep = 0.05f;

void WEffectEditorWidget::Draw(FEffectEditorData& Data, IEditorContext& Editor, FVector2 Size)
{
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::BeginRegion("EffectEditor.Problem", Size);
        LUILibrary::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    const float Rows = static_cast<float>(LMathLibrary::Clamp(Data.Effect.Emitters.Num(), 2, 6));
    const float Timeline = LMathLibrary::Min(LUILibrary::Scaled(TimelineRest + TimelineRow * Rows), Size.Y * 0.45f);
    LUILibrary::BeginGroup();
    LUILibrary::BeginRegion("EffectEditor.Preview", FVector2(Size.X, Size.Y - Timeline - LUILibrary::GetItemSpacing().Y), true);
    DrawBar(Data, Editor);
    {
        const WUICanvasWidget Canvas("EffectEditor.Canvas", LUILibrary::GetAvailableSize());
        const FUIColors& Colors = LUILibrary::GetStyle().Colors;
        const float Edge = LUILibrary::Scaled(8.0f);
        Data.Scene->Draw(Canvas);
        Canvas.Text(FVector2(Edge, Edge), FString::Format("{}  \xC2\xB7  {:.2f} ms", FString::FormatCount(Data.Effects->GetParticleCount(), "particle", "particles"), Data.Cost), Colors.TextMuted);
        if (Data.Effect.Emitters.IsEmpty())
        {
            Canvas.Text(FVector2(Edge, Edge + LUILibrary::GetLineHeight(EUIFont::Text) * 1.3f), "Add an emitter below.", Colors.TextFaint);
        }
    }
    LUILibrary::EndRegion();
    DrawTimeline(Data, Editor, FVector2(Size.X, Timeline));
    LUILibrary::EndGroup();
    HandleKeys(Data, Editor);
}

void WEffectEditorWidget::DrawBar(FEffectEditorData& Data, IEditorContext& Editor)
{
    static constexpr FStringView SpeedNames[] = {"0.1\xC3\x97", "1\xC3\x97", "2\xC3\x97"};
    static constexpr FStringView SceneNames[] = {"3D", "2D"};
    if (LUILibrary::IconButton(EUIIcon::RotateCcw, "Play from the Start  (Home)"))
    {
        LEffectEditorLibrary::Restart(Data);
        Data.bPlaying = true;
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(Data.bPlaying ? EUIIcon::Pause : EUIIcon::Play, Data.bPlaying ? "Pause  (Space)" : "Play  (Space)"))
    {
        Data.bPlaying = !Data.bPlaying;
    }
    LUILibrary::SameLine();
    (void)LUILibrary::Segmented("EffectEditor.Speed", SpeedNames, Data.Speed);
    LUILibrary::SameLine();
    int32 Scene = Data.bFlat ? 1 : 0;
    if (LUILibrary::Segmented("EffectEditor.Scene", SceneNames, Scene))
    {
        Data.bFlat = Scene == 1;
        Data.bFits = true;
    }
    LUILibrary::Tooltip("Shows the effect as in a 3D or a 2D scene. In a 2D scene its particles stay on the plane");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Move", Data.bMoves ? EUIButton::Primary : EUIButton::Secondary))
    {
        Data.bMoves = !Data.bMoves;
        Data.bFits = true;
    }
    LUILibrary::Tooltip("Moves the effect in a circle, to see trails and what comes along its way");
    if (LEffectEditorLibrary::NeedsFloor(Data.Effect))
    {
        LUILibrary::SameLine();
        LUILibrary::AlignToFields();
        LUILibrary::Text("Floor", EUITone::Muted);
        LUILibrary::SameLine();
        LUILibrary::SetNextWidth(LUILibrary::Scaled(FloorWidth));
        FUIDragFloat Options;
        Options.Unit = "cm";
        Options.Decimals = 0;
        (void)LUILibrary::DragFloat("Floor", Data.Floor, Options);
        LUILibrary::Tooltip("How high the floor of this preview is, seen from the middle of the effect. In a scene, particles hit what has a collider");
    }
    if (Data.bReadOnly)
    {
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Copy to Change", EUIIcon::Copy));
        if (LUILibrary::Button("Copy to Change", EUIButton::Primary, EUIIcon::Copy))
        {
            WMenuListWidget::Notify(LEffectEditorLibrary::MakeCopy(Data, Editor));
        }
        LUILibrary::Tooltip("Copy to Change\nThis effect comes with the engine, so it stays as it is. Puts a copy into Content and opens it.");
    }
}

void WEffectEditorWidget::DrawTimeline(FEffectEditorData& Data, IEditorContext& Editor, FVector2 Size)
{
    LUILibrary::BeginRegion("EffectEditor.Timeline", Size, true);
    LUILibrary::AlignToFields();
    LUILibrary::TextInFont("Emitters", EUIFont::Strong);
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(Data.bReadOnly);
        if (LUILibrary::Button("Add Emitter", EUIButton::Secondary, EUIIcon::Plus))
        {
            LUILibrary::OpenPopupMenu(AddMenuId);
        }
    }
    LUILibrary::Tooltip("Adds dots to start from, or a copy of an emitter of another effect");
    const auto DrawMenu = [&Data, &Editor](FStringView Id, const TFunction<TArray<FMenuItem>()>& Build)
    {
        if (LUILibrary::BeginPopupMenu(Id))
        {
            const TArray<FMenuItem> Items = Build();
            WMenuListWidget::DrawAndRun(Items, [&Data, &Editor](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
            {
                LEffectEditorLibrary::RunAction(Data, Editor, Item);
                return FString();
            });
            LUILibrary::EndPopupMenu();
        }
    };
    if (LUILibrary::BeginPopupMenu(AddMenuId))
    {
        // There are as many as all effects have together, so it has a search
        const TArray<FMenuItem> Items = LEffectEditorLibrary::BuildAddMenu(Editor);
        if (const FMenuChoice Choice = WMenuListWidget::DrawSearched(Items, "Search emitters"); Choice.IsSet())
        {
            LEffectEditorLibrary::RunAction(Data, Editor, Items[Choice.Index]);
        }
        LUILibrary::EndPopupMenu();
    }
    if (!Data.Timeline.IsChanging())
    {
        // Room after the last bar, to start one later or let it run longer
        Data.TimelineLength = LEffectEditorLibrary::GetLength(Data.Effect) * TimelineRoom;
    }
    const FTimelineView View = MakeTimeline(Data);
    const FTimelineEvents Events = WTimelineWidget::Draw("EffectEditor.Rows", LUILibrary::GetAvailableSize(), View, Data.Timeline);
    if (Events.Time.IsSet())
    {
        LEffectEditorLibrary::GoTo(Data, Events.Time.GetValue());
    }
    if (Events.Chosen.IsSet() && Events.Chosen.GetValue() != IndexNone)
    {
        Data.Emitter = Events.Chosen.GetValue();
    }
    if (Events.Changed.IsSet() && !Data.bReadOnly)
    {
        MoveEmitter(Data, Events.Changed.GetValue());
    }
    if (Events.Menu.IsSet() && !Data.bReadOnly)
    {
        Data.Emitter = Events.Menu->Id != IndexNone ? Events.Menu->Id : Data.Emitter;
        LUILibrary::OpenPopupMenu(Events.Menu->Id != IndexNone ? EmitterMenuId : AddMenuId);
    }
    if (Events.Added.IsSet() && !Data.bReadOnly)
    {
        LUILibrary::OpenPopupMenu(AddMenuId);
    }
    DrawMenu(EmitterMenuId, [&Data]() { return LEffectEditorLibrary::BuildEmitterMenu(Data); });
    LUILibrary::EndRegion();
}

FTimelineView WEffectEditorWidget::MakeTimeline(const FEffectEditorData& Data)
{
    FTimelineView View;
    View.Length = Data.TimelineLength;
    const float Round = LEffectEditorLibrary::GetLength(Data.Effect);
    View.Step = SnapStep;
    const bool bLoops = Data.Effect.Emitters.ContainsByPredicate([](const FParticleEmitter& Emitter) { return Emitter.bLoops; });
    View.Time = bLoops ? LMathLibrary::Wrap(Data.Time, Round) : LMathLibrary::Min(Data.Time, View.Length);
    const TArray<int32> Counts = Data.Effects->GetEmitterCounts(Data.Play);
    for (int32 Index = 0; Index < Data.Effect.Emitters.Num(); ++Index)
    {
        const FParticleEmitter& Emitter = Data.Effect.Emitters[Index];
        View.Tracks.Add(Emitter.Name);
        FTimelineItem& Item = View.Items.Emplace();
        Item.Id = Index;
        Item.Track = Index;
        Item.Start = Emitter.Delay;
        Item.Length = Emitter.Duration;
        Item.Color = LTimelinesLibrary::GetTypeColor(Index);
        Item.bChosen = Index == Data.Emitter;
        const int32 Count = Counts.IsValidIndex(Index) ? Counts[Index] : 0;
        const bool bWaits = Emitter.WaitsForOthers();
        Item.Start = bWaits ? 0.0f : Item.Start;
        Item.Length = bWaits ? Round : Item.Length;
        Item.Text = !Emitter.bOn ? FString("Left out") : FString::Format("{}{}", Count, bWaits ? "  \xC2\xB7  after another" : Emitter.bLoops ? "  \xC2\xB7  loops" : "");
        if (!Emitter.bOn)
        {
            Item.Color = Item.Color.WithAlpha(70);
        }
        else if (FString Problem = LEffectEditorLibrary::FindProblem(Data.Effect, Index, Count); !Problem.IsEmpty())
        {
            Item.Problem = MoveTemp(Problem);
        }
    }
    return View;
}

void WEffectEditorWidget::MoveEmitter(FEffectEditorData& Data, const FTimelineChange& Change)
{
    if (!Data.Effect.Emitters.IsValidIndex(Change.Id))
    {
        return;
    }
    FParticleEmitter& Emitter = Data.Effect.Emitters[Change.Id];
    if (!Emitter.WaitsForOthers() && (Emitter.Delay != Change.Start || Emitter.Duration != Change.Length))
    {
        Emitter.Delay = LMathLibrary::Max(Change.Start, 0.0f);
        Emitter.Duration = LMathLibrary::Max(Change.Length, SnapStep);
        LEffectEditorLibrary::MarkChanged(Data);
    }
}

void WEffectEditorWidget::HandleKeys(FEffectEditorData& Data, IEditorContext& Editor)
{
    if (!LUILibrary::IsPanelFocused())
    {
        return;
    }
    for (const FStringView Key : {FStringView("Space"), FStringView("Home"), FStringView("Ctrl D"), FStringView("Del")})
    {
        LUILibrary::HoldShortcut(Key);
    }
    if (LUILibrary::IsShortcutPressed("Space"))
    {
        Data.bPlaying = !Data.bPlaying;
    }
    if (LUILibrary::IsShortcutPressed("Home"))
    {
        LEffectEditorLibrary::Restart(Data);
        Data.bPlaying = true;
    }
    if (!Data.bReadOnly && LUILibrary::IsShortcutPressed("Ctrl D"))
    {
        LEffectEditorLibrary::RunAction(Data, Editor, LMenusLibrary::Action("Duplicate", EEffectAction::DuplicateEmitter));
    }
    if (!Data.bReadOnly && LUILibrary::IsShortcutPressed("Del"))
    {
        LEffectEditorLibrary::RunAction(Data, Editor, LMenusLibrary::Action("Delete", EEffectAction::DeleteEmitter));
    }
}
