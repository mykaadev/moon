#include "AnimationEditor/AnimationGraphEditor/Widgets/WAnimationGraphPaneWidget.h"

#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "Animation/Animators/Libraries/LAnimatorPlaysLibrary.h"
#include "AnimationEditor/AnimationGraphEditor/Libraries/LAnimationGraphPaneLibrary.h"
#include "AnimationEditor/AnimationGraphEditor/Objects/MAnimationGraphPane.h"
#include "AnimationEditor/AnimationGraphEditor/Types/FAnimationGraphPaneData.h"
#include "AnimationEditor/AnimationGraphEditor/Widgets/WBlendSpacePadWidget.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Objects/MWorld.h"

// The part of the panel that the picture takes, and its most height in UI pixels
static constexpr float PictureShare = 0.42f;
static constexpr float MostPicture = 320.0f;

// The sides of the pad for a direction, and the height of a row, in UI pixels
static constexpr float PadSize = 52.0f;
static constexpr float RowHeight = 22.0f;

// The part of the width where the fields of the values start
static constexpr float LabelShare = 0.42f;

WAnimationGraphPaneWidget::WAnimationGraphPaneWidget(FAnimationGraphPaneData& InData, IEditorContext& InEditor)
    : Data(InData), Editor(InEditor)
{
}

void WAnimationGraphPaneWidget::Draw(FVector2 Size)
{
    LUILibrary::BeginRegion("AnimationGraphPane", Size, true);
    const CAnimationGraphStateComponent* const State = LAnimationGraphPaneLibrary::FindState(Data);
    if (State == nullptr)
    {
        LUILibrary::EndRegion();
        return;
    }
    const FAnimationSet* const Set = LAnimationGraphPaneLibrary::FindSet(Data, Editor);
    DrawBar();
    DrawPicture(*State, Set, FVector2(LUILibrary::GetAvailableSize().X, LMathLibrary::Min(Size.Y * PictureShare, LUILibrary::Scaled(MostPicture))));
    LUILibrary::BeginRegion("AnimationGraphPane.Lists", LUILibrary::GetAvailableSize());
    DrawValues(*State);
    if (Set != nullptr)
    {
        DrawSlots(*State, *Set);
    }
    WBlendSpacePadWidget(Data, Editor).Draw();
    DrawWays(*State);
    if (Set != nullptr)
    {
        DrawSequences(*Set);
    }
    LUILibrary::EndRegion();
    LUILibrary::EndRegion();
}

void WAnimationGraphPaneWidget::DrawBar()
{
    LUILibrary::AlignToFields();
    if (Data.Live.IsValid())
    {
        LUILibrary::Icon(EUIIcon::Play);
        LUILibrary::SameLine();
        LUILibrary::TextInFont(Data.Live.GetName(), EUIFont::Strong);
        LUILibrary::Tooltip("The character of the running game that shows here. Select another one in the scene to watch that one.");
        return;
    }
    LUILibrary::TextInFont("Preview", EUIFont::Strong);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetFieldHeight() * 2.0f + LUILibrary::GetItemSpacing().X);
    if (LUILibrary::IconButton(EUIIcon::RefreshCw, "Restart\nThe values go back to what they are at first"))
    {
        LAnimationGraphPaneLibrary::Restart(Data);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(Data.bPlaying ? EUIIcon::Pause : EUIIcon::Play, Data.bPlaying ? "Hold the Preview" : "Play the Preview"))
    {
        Data.bPlaying = !Data.bPlaying;
    }
}

void WAnimationGraphPaneWidget::DrawPicture(const CAnimationGraphStateComponent& State, const FAnimationSet* Set, FVector2 Size)
{
    const WUICanvasWidget Canvas("AnimationGraphPane.Picture", Size);
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Edge = LUILibrary::Scaled(8.0f);
    Canvas.FillRect(FVector2(), Size, Colors.Field, LUILibrary::Scaled(3.0f));
    if (Set == nullptr)
    {
        (void)Canvas.TextWrapped(FVector2(Edge, Edge), Size.X - Edge * 2.0f, "Choose an animation set. Click on the empty graph to see its field at the right.", Colors.TextMuted);
        return;
    }
    const FCharacterPlace Place = WCharacterWidget::Fit(Data.Room, Size);
    if (Data.Scene.IsValid())
    {
        Data.Scene->Draw(Canvas);
    }
    else
    {
        Canvas.Line(FVector2(0.0f, Place.Origin.Y), FVector2(Size.X, Place.Origin.Y), Colors.Line);
    }
    const CAnimatorStateComponent& Shown = FindShown();
    const FAnimationSequence* const Sequence = LAnimationSetsLibrary::FindSequence(*Set, Shown.Main.Play.Sequence);
    if (Sequence == nullptr)
    {
        (void)Canvas.TextWrapped(FVector2(Edge, Edge), Size.X - Edge * 2.0f, "Nothing plays yet. Double-click the state machine to open it, and drag a sequence into it.", Colors.TextMuted);
        return;
    }
    const CAnimatorComponent* const Animator = Data.Live.IsValid() ? Data.Live.FindComponent<CAnimatorComponent>() : nullptr;
    if (!Data.Scene.IsValid())
    {
        WCharacterWidget::Draw(Canvas, Editor, Animator != nullptr ? *Animator : CAnimatorComponent(), *Set, Shown, Place);
    }

    // The states above, and the sequence with its time below
    const float Line = LUILibrary::GetLineHeight(EUIFont::Text);
    Canvas.TextInBox(FVector2(Edge, Edge), FVector2(Size.X - Edge, Edge + Line), LAnimationGraphStatesLibrary::GetStateText(State), Colors.Warning);
    const TArray<FString> Playing = FindPlaying();
    const FString Time = FString::Format("{:.2f} / {:.2f} s", Shown.Main.Play.Time, Shown.Main.Length);
    const float Low = Size.Y - Edge - Line;
    Canvas.TextInBox(FVector2(Edge, Low), FVector2(Size.X - Edge * 2.0f - LUILibrary::MeasureText(Time), Size.Y), FString::Join(Playing, " + "), Colors.TextMuted);
    Canvas.Text(FVector2(Size.X - Edge - LUILibrary::MeasureText(Time), Low), Time, Colors.TextFaint);
    Canvas.FillRect(FVector2(0.0f, Size.Y - LUILibrary::Scaled(2.0f)), FVector2(Size.X * LAnimatorPlaysLibrary::GetShare(Shown.Main), Size.Y), Colors.Warning);
}

const CAnimatorStateComponent& WAnimationGraphPaneWidget::FindShown() const
{
    const CAnimatorStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponent<CAnimatorStateComponent>() : nullptr;
    return Live != nullptr ? *Live : Data.Shown;
}

TArray<FString> WAnimationGraphPaneWidget::FindPlaying() const
{
    const CAnimatorStateComponent& Shown = FindShown();
    TArray<FString> Names;
    Names.Add(Shown.Main.Play.Sequence);
    for (const FAnimatorPlay& Layer : Shown.Layers)
    {
        if (!Names.Contains(Layer.Play.Sequence))
        {
            Names.Add(Layer.Play.Sequence);
        }
    }
    return Names;
}

void WAnimationGraphPaneWidget::DrawValues(const CAnimationGraphStateComponent& State)
{
    LUILibrary::SectionLabel("Values");
    const TArray<FAnimationValue>& Values = State.Program->Source.Values;
    if (Values.IsEmpty())
    {
        LUILibrary::TextWrapped("Rules look at values such as Speed. Click on the empty graph, and add one under Values at the right.", EUITone::Muted);
    }
    for (int32 Index = 0; Index < Values.Num(); ++Index)
    {
        const MUIIdScope Scope(FString::Format("Value{}", Index));
        const bool bFollows = Data.Live.IsValid() && !Values[Index].From.IsEmpty();
        LUILibrary::AlignToFields();
        LUILibrary::TextClipped(Values[Index].Name, LUILibrary::GetAvailableSize().X * LabelShare);
        if (!Values[Index].From.IsEmpty())
        {
            LUILibrary::Tooltip(bFollows ? FString::Format("Follows {}", Values[Index].From) : FString::Format("In the game it follows {}. Here you set it.", Values[Index].From));
        }
        LUILibrary::SameLine(LUILibrary::GetItemSpacing().X);
        const MUIDisabledScope Disabled(bFollows);
        DrawValue(State.Values[CAnimationGraphStateComponent::FirstValue + Index], Index);
    }
}

void WAnimationGraphPaneWidget::DrawValue(const FNamedValue& Value, int32 Place)
{
    FNamedValue Edited = Value;
    bool bChanged = false;
    LUILibrary::AlignRight(LUILibrary::GetAvailableSize().X);
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    switch (Value.Kind)
    {
    case EValueKind::Number:
        bChanged = LUILibrary::DragFloat("Number", Edited.Number.X);
        break;
    case EValueKind::Flag:
    {
        bool bOn = Value.IsOn();
        bChanged = LUILibrary::Checkbox("", bOn);
        Edited.Number.X = bOn ? 1.0f : 0.0f;
        break;
    }
    case EValueKind::Trigger:
        bChanged = LUILibrary::Button(Value.IsOn() ? "Waits for an arrow" : "Fire", Value.IsOn() ? EUIButton::Primary : EUIButton::Secondary);
        LUILibrary::Tooltip("Turns the trigger on. An arrow that uses it turns it off again.");
        Edited.Number.X = 1.0f;
        break;
    case EValueKind::Text:
        bChanged = LUILibrary::TextField("Text", Edited.Text);
        break;
    case EValueKind::Direction:
        bChanged = DrawPad(Edited.Number);
        break;
    case EValueKind::Place:
        bChanged = DrawPlace(Edited.Place);
        break;
    }
    if (bChanged)
    {
        LAnimationGraphPaneLibrary::SetValue(Data, Place, Edited);
    }
}

bool WAnimationGraphPaneWidget::DrawPlace(FVector& Place)
{
    const float Gap = LUILibrary::GetItemSpacing().X * 0.5f;
    const float Width = (LUILibrary::GetAvailableSize().X - Gap * 2.0f) / 3.0f;
    bool bChanged = false;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        if (Axis > 0)
        {
            LUILibrary::SameLine(Gap);
        }
        LUILibrary::SetNextWidth(Width);
        bChanged |= LUILibrary::DragFloat(FString::Format("Place{}", Axis), Place[Axis]);
        LUILibrary::Tooltip("A place in the scene: X, Y and Z in centimeters. In this preview the character stands at 0, 0, 0 and looks along X.");
    }
    return bChanged;
}

bool WAnimationGraphPaneWidget::DrawPad(FVector2& Way) const
{
    const float Side = LUILibrary::Scaled(PadSize);
    const WUICanvasWidget Canvas("Pad", FVector2(Side, Side));
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Middle = FVector2(Side, Side) * 0.5f;
    const float Radius = Side * 0.5f - LUILibrary::Scaled(4.0f);
    Canvas.FillCircle(Middle, Radius, Colors.Field);
    Canvas.StrokeCircle(Middle, Radius, Canvas.IsHovered() ? Colors.TextMuted : Colors.Line, LUILibrary::Scaled(1.5f));

    // A way that is longer than 1, such as a speed, ends at the ring
    const bool bModel = Data.Scene.IsValid();
    const FVector2 Shown = (bModel ? FVector2(Way.Y, -Way.X) : FVector2(Way.X, -Way.Y)) * (Radius / LMathLibrary::Max(Way.Length(), 1.0f));
    Canvas.Line(Middle, Middle + Shown, Colors.Accent, LUILibrary::Scaled(2.0f));
    Canvas.FillCircle(Middle + Shown, LUILibrary::Scaled(4.0f), Colors.Accent);
    LUILibrary::Tooltip("Drag to turn the character. A double click takes the direction away.");
    if (Canvas.WasDoubleClicked())
    {
        Way = FVector2();
        return true;
    }
    if (!Canvas.IsDragging(EUIMouseButton::Left))
    {
        return false;
    }
    const FVector2 To = (Canvas.GetMousePosition() - Middle) * (1.0f / Radius);
    const FVector2 Turned = (bModel ? FVector2(-To.Y, To.X) : FVector2(To.X, -To.Y)) * (1.0f / LMathLibrary::Max(To.Length(), 1.0f));
    const bool bChanged = Turned.Length() > 0.1f && Turned != Way;
    Way = bChanged ? Turned : Way;
    return bChanged;
}

void WAnimationGraphPaneWidget::DrawSlots(const CAnimationGraphStateComponent& State, const FAnimationSet& Set)
{
    const TArray<FString>& Slots = State.Program->Slots;
    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
        const MUIIdScope Scope(FString::Format("Slot{}", Index));
        const FString& Playing = State.Overs[Index].Sequence;
        LUILibrary::AlignToFields();
        LUILibrary::TextClipped(Slots[Index].IsEmpty() ? FString("Slot") : FString::Format("Slot {}", Slots[Index]), LUILibrary::GetAvailableSize().X * LabelShare);
        LUILibrary::SameLine();
        if (LUILibrary::Button(Playing.IsEmpty() ? FStringView("Play Over...") : FStringView(Playing), Playing.IsEmpty() ? EUIButton::Secondary : EUIButton::Primary))
        {
            LUILibrary::OpenPopupMenu("Sequences");
        }
        LUILibrary::Tooltip("Plays a sequence over what is linked to the slot, as LAnimatorsLibrary::PlayOver does in the game.");
        if (!Playing.IsEmpty())
        {
            LUILibrary::SameLine();
            if (LUILibrary::IconButton(EUIIcon::X, "Stop"))
            {
                LAnimationGraphPaneLibrary::PlayOver(Data, Index, "");
            }
        }
        if (LUILibrary::BeginPopupMenu("Sequences"))
        {
            for (const FAnimationSequence& Sequence : Set.Sequences)
            {
                if (LUILibrary::MenuItem(Sequence.Name))
                {
                    LAnimationGraphPaneLibrary::PlayOver(Data, Index, Sequence.Name);
                }
            }
            LUILibrary::EndPopupMenu();
        }
    }
}

void WAnimationGraphPaneWidget::DrawWays(const CAnimationGraphStateComponent& State)
{
    const TArray<FAnimationGraphWay> Ways = LAnimationGraphStatesLibrary::FindWays(State, Data.Live);
    if (Ways.IsEmpty())
    {
        return;
    }
    LUILibrary::Space();
    LUILibrary::SectionLabel("Arrows Out");
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    int32 Taken = IndexNone;
    for (int32 Index = 0; Index < Ways.Num(); ++Index)
    {
        const FAnimationGraphWay& Way = Ways[Index];
        const float Width = LUILibrary::GetAvailableSize().X;
        const float Left = LUILibrary::Scaled(20.0f);
        const float Line = LUILibrary::GetLineHeight(EUIFont::Text);
        const float Words = Way.Waits.IsEmpty() ? 0.0f : WUICanvasWidget::MeasureWrapped(Way.Waits, Width - Left - LUILibrary::Scaled(4.0f));
        const WUICanvasWidget Canvas(FString::Format("Way{}", Index), FVector2(Width, Line + Words + LUILibrary::Scaled(8.0f)));
        const float Top = LUILibrary::Scaled(4.0f);
        if (Canvas.IsHovered())
        {
            Canvas.FillRect(FVector2(), Canvas.GetSize(), Colors.Hover, LUILibrary::Scaled(3.0f));
            LUILibrary::Tooltip(Way.To != IndexNone ? "Click to take this arrow now, whatever its rules say." : "It leads on from there when the rules of the conduit hold.");
        }
        Canvas.Icon(EUIIcon::ChevronRight, FVector2(LUILibrary::Scaled(9.0f), Top + Line * 0.5f), LUILibrary::Scaled(12.0f), Way.Waits.IsEmpty() ? Colors.Ok : Colors.TextFaint);
        Canvas.TextInBox(FVector2(Left, Top), FVector2(Width, Top + Line), Way.Name, Colors.Text);
        if (!Way.Waits.IsEmpty())
        {
            (void)Canvas.TextWrapped(FVector2(Left, Top + Line), Width - Left - LUILibrary::Scaled(4.0f), Way.Waits, Colors.TextMuted);
        }
        Taken = Canvas.WasClicked() ? Way.To : Taken;
    }
    LAnimationGraphPaneLibrary::Go(Data, Taken);
}

void WAnimationGraphPaneWidget::DrawSequences(const FAnimationSet& Set)
{
    const TArray<FString> Playing = FindPlaying();
    LUILibrary::Space();
    LUILibrary::SectionLabel("Sequences");
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    for (const FAnimationSequence& Sequence : Set.Sequences)
    {
        const WUICanvasWidget Canvas(FString::Format("Sequence.{}", Sequence.Name), FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(RowHeight)));
        const float Middle = Canvas.GetSize().Y * 0.5f;
        const float Words = LMathLibrary::Round(Middle - LUILibrary::GetLineHeight(EUIFont::Text) * 0.5f);
        if (Canvas.IsHovered())
        {
            Canvas.FillRect(FVector2(), Canvas.GetSize(), Colors.Hover, LUILibrary::Scaled(3.0f));
            LUILibrary::Tooltip("Drag it onto the graph. In a state machine it becomes a state, and elsewhere a node that plays it.");
        }
        Canvas.Icon(EUIIcon::Film, FVector2(LUILibrary::Scaled(10.0f), Middle), LUILibrary::Scaled(12.0f), Playing.Contains(Sequence.Name) ? Colors.Warning : Colors.TextMuted);
        Canvas.TextInBox(FVector2(LUILibrary::Scaled(20.0f), Words), Canvas.GetSize(), Sequence.Name, Colors.Text);
        if (Canvas.BeginDragSource(MAnimationGraphPane::SequenceDrag, Sequence.Name))
        {
            LUILibrary::Icon(EUIIcon::Film);
            LUILibrary::SameLine();
            LUILibrary::Text(Sequence.Name);
            LUILibrary::EndDragSource();
        }
    }
}
