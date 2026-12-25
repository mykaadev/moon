#include "AnimationGraphEditor/UI/SAnimationGraphPane.h"

#include "AnimationGraphEditor/Data/FAnimationGraphPaneData.h"
#include "AnimationGraphEditor/Library/FAnimationGraphPane.h"
#include "AnimationGraphEditor/MAnimationGraphPane.h"
#include "AnimationGraphEditor/UI/SBlendSpacePad.h"
#include "AnimationGraphs/Library/FAnimationGraphStates.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Library/FAnimatorPlays.h"
#include "EditorContext/MEditorContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIScopes.h"

// The part of the panel that the picture takes, and its most height in UI pixels
static constexpr float PictureShare = 0.42f;
static constexpr float MostPicture = 320.0f;

// The sides of the pad for a direction, and the height of a row, in UI pixels
static constexpr float PadSize = 52.0f;
static constexpr float RowHeight = 22.0f;

// The part of the width where the fields of the values start
static constexpr float LabelShare = 0.42f;

SAnimationGraphPane::SAnimationGraphPane(FAnimationGraphPaneData& InData, MEditorContext& InEditor)
    : Data(InData), Editor(InEditor)
{
}

void SAnimationGraphPane::Draw(FVector2 Size)
{
    SUI::BeginRegion("AnimationGraphPane", Size, true);
    const FAnimationGraphStateComponent* const State = FAnimationGraphPane::FindState(Data);
    if (State == nullptr)
    {
        SUI::EndRegion();
        return;
    }
    const FAnimationSet* const Set = FAnimationGraphPane::FindSet(Data, Editor);
    DrawBar();
    DrawPicture(*State, Set, FVector2(SUI::GetAvailableSize().X, FMath::Min(Size.Y * PictureShare, SUI::Scaled(MostPicture))));
    SUI::BeginRegion("AnimationGraphPane.Lists", SUI::GetAvailableSize());
    DrawValues(*State);
    if (Set != nullptr)
    {
        DrawSlots(*State, *Set);
    }
    SBlendSpacePad(Data, Editor).Draw();
    DrawWays(*State);
    if (Set != nullptr)
    {
        DrawSequences(*Set);
    }
    SUI::EndRegion();
    SUI::EndRegion();
}

void SAnimationGraphPane::DrawBar()
{
    SUI::AlignToFields();
    if (Data.Live.IsValid())
    {
        SUI::Icon(EUIIcon::Play);
        SUI::SameLine();
        SUI::TextInFont(Data.Live.GetName(), EUIFont::Strong);
        SUI::Tooltip("The character of the running game that shows here. Select another one in the scene to watch that one.");
        return;
    }
    SUI::TextInFont("Preview", EUIFont::Strong);
    SUI::SameLine();
    SUI::AlignRight(SUI::GetFieldHeight() * 2.0f + SUI::GetItemSpacing().X);
    if (SUI::IconButton(EUIIcon::RefreshCw, "Restart\nThe values go back to what they are at first"))
    {
        FAnimationGraphPane::Restart(Data);
    }
    SUI::SameLine();
    if (SUI::IconButton(Data.bPlaying ? EUIIcon::Pause : EUIIcon::Play, Data.bPlaying ? "Hold the Preview" : "Play the Preview"))
    {
        Data.bPlaying = !Data.bPlaying;
    }
}

void SAnimationGraphPane::DrawPicture(const FAnimationGraphStateComponent& State, const FAnimationSet* Set, FVector2 Size)
{
    const SUICanvas Canvas("AnimationGraphPane.Picture", Size);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Edge = SUI::Scaled(8.0f);
    Canvas.FillRect(FVector2(), Size, Colors.Field, SUI::Scaled(3.0f));
    if (Set == nullptr)
    {
        (void)Canvas.TextWrapped(FVector2(Edge, Edge), Size.X - Edge * 2.0f, "Choose an animation set. Click on the empty graph to see its field at the right.", Colors.TextMuted);
        return;
    }
    const FCharacterPlace Place = SCharacter::Fit(Data.Room, Size);
    if (Data.Scene.IsValid())
    {
        Data.Scene->Draw(Canvas);
    }
    else
    {
        Canvas.Line(FVector2(0.0f, Place.Origin.Y), FVector2(Size.X, Place.Origin.Y), Colors.Line);
    }
    const FAnimatorStateComponent& Shown = FindShown();
    const FAnimationSequence* const Sequence = FAnimationSets::FindSequence(*Set, Shown.Main.Play.Sequence);
    if (Sequence == nullptr)
    {
        (void)Canvas.TextWrapped(FVector2(Edge, Edge), Size.X - Edge * 2.0f, "Nothing plays yet. Double-click the state machine to open it, and drag a sequence into it.", Colors.TextMuted);
        return;
    }
    const FAnimatorComponent* const Animator = Data.Live.IsValid() ? Data.Live.FindComponent<FAnimatorComponent>() : nullptr;
    if (!Data.Scene.IsValid())
    {
        SCharacter::Draw(Canvas, Editor, Animator != nullptr ? *Animator : FAnimatorComponent(), *Set, Shown, Place);
    }

    // The states above, and the sequence with its time below
    const float Line = SUI::GetLineHeight(EUIFont::Text);
    Canvas.TextInBox(FVector2(Edge, Edge), FVector2(Size.X - Edge, Edge + Line), FAnimationGraphStates::GetStateText(State), Colors.Warning);
    const TArray<FString> Playing = FindPlaying();
    const FString Time = FString::Format("{:.2f} / {:.2f} s", Shown.Main.Play.Time, Shown.Main.Length);
    const float Low = Size.Y - Edge - Line;
    Canvas.TextInBox(FVector2(Edge, Low), FVector2(Size.X - Edge * 2.0f - SUI::MeasureText(Time), Size.Y), FString::Join(Playing, " + "), Colors.TextMuted);
    Canvas.Text(FVector2(Size.X - Edge - SUI::MeasureText(Time), Low), Time, Colors.TextFaint);
    Canvas.FillRect(FVector2(0.0f, Size.Y - SUI::Scaled(2.0f)), FVector2(Size.X * FAnimatorPlays::GetShare(Shown.Main), Size.Y), Colors.Warning);
}

const FAnimatorStateComponent& SAnimationGraphPane::FindShown() const
{
    const FAnimatorStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponent<FAnimatorStateComponent>() : nullptr;
    return Live != nullptr ? *Live : Data.Shown;
}

TArray<FString> SAnimationGraphPane::FindPlaying() const
{
    const FAnimatorStateComponent& Shown = FindShown();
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

void SAnimationGraphPane::DrawValues(const FAnimationGraphStateComponent& State)
{
    SUI::SectionLabel("Values");
    const TArray<FAnimationValue>& Values = State.Program->Source.Values;
    if (Values.IsEmpty())
    {
        SUI::TextWrapped("Rules look at values such as Speed. Click on the empty graph, and add one under Values at the right.", EUITone::Muted);
    }
    for (int32 Index = 0; Index < Values.Num(); ++Index)
    {
        const SUIIdScope Scope(FString::Format("Value{}", Index));
        const bool bFollows = Data.Live.IsValid() && !Values[Index].From.IsEmpty();
        SUI::AlignToFields();
        SUI::TextClipped(Values[Index].Name, SUI::GetAvailableSize().X * LabelShare);
        if (!Values[Index].From.IsEmpty())
        {
            SUI::Tooltip(bFollows ? FString::Format("Follows {}", Values[Index].From) : FString::Format("In the game it follows {}. Here you set it.", Values[Index].From));
        }
        SUI::SameLine(SUI::GetItemSpacing().X);
        const SUIDisabledScope Disabled(bFollows);
        DrawValue(State.Values[FAnimationGraphStateComponent::FirstValue + Index], Index);
    }
}

void SAnimationGraphPane::DrawValue(const FNamedValue& Value, int32 Place)
{
    FNamedValue Edited = Value;
    bool bChanged = false;
    SUI::AlignRight(SUI::GetAvailableSize().X);
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    switch (Value.Kind)
    {
    case EValueKind::Number:
        bChanged = SUI::DragFloat("Number", Edited.Number.X);
        break;
    case EValueKind::Flag:
    {
        bool bOn = Value.IsOn();
        bChanged = SUI::Checkbox("", bOn);
        Edited.Number.X = bOn ? 1.0f : 0.0f;
        break;
    }
    case EValueKind::Trigger:
        bChanged = SUI::Button(Value.IsOn() ? "Waits for an arrow" : "Fire", Value.IsOn() ? EUIButton::Primary : EUIButton::Secondary);
        SUI::Tooltip("Turns the trigger on. An arrow that uses it turns it off again.");
        Edited.Number.X = 1.0f;
        break;
    case EValueKind::Text:
        bChanged = SUI::TextField("Text", Edited.Text);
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
        FAnimationGraphPane::SetValue(Data, Place, Edited);
    }
}

bool SAnimationGraphPane::DrawPlace(FVector& Place)
{
    const float Gap = SUI::GetItemSpacing().X * 0.5f;
    const float Width = (SUI::GetAvailableSize().X - Gap * 2.0f) / 3.0f;
    bool bChanged = false;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        if (Axis > 0)
        {
            SUI::SameLine(Gap);
        }
        SUI::SetNextWidth(Width);
        bChanged |= SUI::DragFloat(FString::Format("Place{}", Axis), Place[Axis]);
        SUI::Tooltip("A place in the scene: X, Y and Z in centimeters. In this preview the character stands at 0, 0, 0 and looks along X.");
    }
    return bChanged;
}

bool SAnimationGraphPane::DrawPad(FVector2& Way) const
{
    const float Side = SUI::Scaled(PadSize);
    const SUICanvas Canvas("Pad", FVector2(Side, Side));
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Middle = FVector2(Side, Side) * 0.5f;
    const float Radius = Side * 0.5f - SUI::Scaled(4.0f);
    Canvas.FillCircle(Middle, Radius, Colors.Field);
    Canvas.StrokeCircle(Middle, Radius, Canvas.IsHovered() ? Colors.TextMuted : Colors.Line, SUI::Scaled(1.5f));

    // A way that is longer than 1, such as a speed, ends at the ring
    const bool bModel = Data.Scene.IsValid();
    const FVector2 Shown = (bModel ? FVector2(Way.Y, -Way.X) : FVector2(Way.X, -Way.Y)) * (Radius / FMath::Max(Way.Length(), 1.0f));
    Canvas.Line(Middle, Middle + Shown, Colors.Accent, SUI::Scaled(2.0f));
    Canvas.FillCircle(Middle + Shown, SUI::Scaled(4.0f), Colors.Accent);
    SUI::Tooltip("Drag to turn the character. A double click takes the direction away.");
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
    const FVector2 Turned = (bModel ? FVector2(-To.Y, To.X) : FVector2(To.X, -To.Y)) * (1.0f / FMath::Max(To.Length(), 1.0f));
    const bool bChanged = Turned.Length() > 0.1f && Turned != Way;
    Way = bChanged ? Turned : Way;
    return bChanged;
}

void SAnimationGraphPane::DrawSlots(const FAnimationGraphStateComponent& State, const FAnimationSet& Set)
{
    const TArray<FString>& Slots = State.Program->Slots;
    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
        const SUIIdScope Scope(FString::Format("Slot{}", Index));
        const FString& Playing = State.Overs[Index].Sequence;
        SUI::AlignToFields();
        SUI::TextClipped(Slots[Index].IsEmpty() ? FString("Slot") : FString::Format("Slot {}", Slots[Index]), SUI::GetAvailableSize().X * LabelShare);
        SUI::SameLine();
        if (SUI::Button(Playing.IsEmpty() ? FStringView("Play Over...") : FStringView(Playing), Playing.IsEmpty() ? EUIButton::Secondary : EUIButton::Primary))
        {
            SUI::OpenPopupMenu("Sequences");
        }
        SUI::Tooltip("Plays a sequence over what is linked to the slot, as FAnimators::PlayOver does in the game.");
        if (!Playing.IsEmpty())
        {
            SUI::SameLine();
            if (SUI::IconButton(EUIIcon::X, "Stop"))
            {
                FAnimationGraphPane::PlayOver(Data, Index, "");
            }
        }
        if (SUI::BeginPopupMenu("Sequences"))
        {
            for (const FAnimationSequence& Sequence : Set.Sequences)
            {
                if (SUI::MenuItem(Sequence.Name))
                {
                    FAnimationGraphPane::PlayOver(Data, Index, Sequence.Name);
                }
            }
            SUI::EndPopupMenu();
        }
    }
}

void SAnimationGraphPane::DrawWays(const FAnimationGraphStateComponent& State)
{
    const TArray<FAnimationGraphWay> Ways = FAnimationGraphStates::FindWays(State, Data.Live);
    if (Ways.IsEmpty())
    {
        return;
    }
    SUI::Space();
    SUI::SectionLabel("Arrows Out");
    const FUIColors& Colors = SUI::GetStyle().Colors;
    int32 Taken = IndexNone;
    for (int32 Index = 0; Index < Ways.Num(); ++Index)
    {
        const FAnimationGraphWay& Way = Ways[Index];
        const float Width = SUI::GetAvailableSize().X;
        const float Left = SUI::Scaled(20.0f);
        const float Line = SUI::GetLineHeight(EUIFont::Text);
        const float Words = Way.Waits.IsEmpty() ? 0.0f : SUICanvas::MeasureWrapped(Way.Waits, Width - Left - SUI::Scaled(4.0f));
        const SUICanvas Canvas(FString::Format("Way{}", Index), FVector2(Width, Line + Words + SUI::Scaled(8.0f)));
        const float Top = SUI::Scaled(4.0f);
        if (Canvas.IsHovered())
        {
            Canvas.FillRect(FVector2(), Canvas.GetSize(), Colors.Hover, SUI::Scaled(3.0f));
            SUI::Tooltip(Way.To != IndexNone ? "Click to take this arrow now, whatever its rules say." : "It leads on from there when the rules of the conduit hold.");
        }
        Canvas.Icon(EUIIcon::ChevronRight, FVector2(SUI::Scaled(9.0f), Top + Line * 0.5f), SUI::Scaled(12.0f), Way.Waits.IsEmpty() ? Colors.Ok : Colors.TextFaint);
        Canvas.TextInBox(FVector2(Left, Top), FVector2(Width, Top + Line), Way.Name, Colors.Text);
        if (!Way.Waits.IsEmpty())
        {
            (void)Canvas.TextWrapped(FVector2(Left, Top + Line), Width - Left - SUI::Scaled(4.0f), Way.Waits, Colors.TextMuted);
        }
        Taken = Canvas.WasClicked() ? Way.To : Taken;
    }
    FAnimationGraphPane::Go(Data, Taken);
}

void SAnimationGraphPane::DrawSequences(const FAnimationSet& Set)
{
    const TArray<FString> Playing = FindPlaying();
    SUI::Space();
    SUI::SectionLabel("Sequences");
    const FUIColors& Colors = SUI::GetStyle().Colors;
    for (const FAnimationSequence& Sequence : Set.Sequences)
    {
        const SUICanvas Canvas(FString::Format("Sequence.{}", Sequence.Name), FVector2(SUI::GetAvailableSize().X, SUI::Scaled(RowHeight)));
        const float Middle = Canvas.GetSize().Y * 0.5f;
        const float Words = FMath::Round(Middle - SUI::GetLineHeight(EUIFont::Text) * 0.5f);
        if (Canvas.IsHovered())
        {
            Canvas.FillRect(FVector2(), Canvas.GetSize(), Colors.Hover, SUI::Scaled(3.0f));
            SUI::Tooltip("Drag it onto the graph. In a state machine it becomes a state, and elsewhere a node that plays it.");
        }
        Canvas.Icon(EUIIcon::Film, FVector2(SUI::Scaled(10.0f), Middle), SUI::Scaled(12.0f), Playing.Contains(Sequence.Name) ? Colors.Warning : Colors.TextMuted);
        Canvas.TextInBox(FVector2(SUI::Scaled(20.0f), Words), Canvas.GetSize(), Sequence.Name, Colors.Text);
        if (Canvas.BeginDragSource(MAnimationGraphPane::SequenceDrag, Sequence.Name))
        {
            SUI::Icon(EUIIcon::Film);
            SUI::SameLine();
            SUI::Text(Sequence.Name);
            SUI::EndDragSource();
        }
    }
}
