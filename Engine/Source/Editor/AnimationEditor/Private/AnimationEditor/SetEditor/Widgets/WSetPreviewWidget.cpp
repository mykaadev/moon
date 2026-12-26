#include "AnimationEditor/SetEditor/Widgets/WSetPreviewWidget.h"

#include "Animation/AnimationSets/Types/AnimationNotifies.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "AnimationEditor/SetEditor/Libraries/LSetEditorLibrary.h"
#include "Application/Objects/MApplication.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Components/CSpriteComponent.h"

// The radius of the ring, in UI pixels
static constexpr float RingRadius = 30.0f;

// The side of the square that changes the size of a box, in UI pixels
static constexpr float GripSize = 5.0f;

void WSetPreviewWidget::Draw(FSetEditorData& Data, IEditorContext& Editor, FVector2 Size)
{
    LUILibrary::BeginRegion("SetEditor.Preview", Size, true);
    DrawBar(Data, Editor);
    if (Data.Scene.IsValid())
    {
        DrawModel(Data, Editor);
    }
    else
    {
        DrawPicture(Data, Editor);
    }
    LUILibrary::EndRegion();
}

void WSetPreviewWidget::DrawModel(FSetEditorData& Data, IEditorContext& Editor)
{
    const WUICanvasWidget Canvas("SetEditor.Canvas", LUILibrary::GetAvailableSize());
    Data.Scene->Draw(Canvas);
    if (const FAnimationSequence* const Shown = LSetEditorLibrary::FindShown(Data))
    {
        DrawWords(Canvas, Data, Editor, *Shown, 0.0f);
    }
}

void WSetPreviewWidget::DrawPicture(FSetEditorData& Data, IEditorContext& Editor)
{
    const WUICanvasWidget Canvas("SetEditor.Canvas", LUILibrary::GetAvailableSize());
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Edge = LUILibrary::Scaled(8.0f);
    const FAnimationSequence* const Shown = LSetEditorLibrary::FindShown(Data);
    if (Shown == nullptr)
    {
        Canvas.Text(FVector2(Edge, Edge), "Add a sequence on the left.", Colors.TextFaint);
        return;
    }
    const FCharacterPlace Place = FindPlace(Data, Editor, *Shown, Canvas.GetSize());
    const FVector2 Ground = FVector2(0.0f, Place.Origin.Y);
    Canvas.Line(Ground, FVector2(Canvas.GetSize().X, Ground.Y), Colors.Line);
    Canvas.Line(FVector2(Place.Origin.X, 0.0f), FVector2(Place.Origin.X, Canvas.GetSize().Y), Colors.Line.WithAlpha(120));
    CAnimatorStateComponent State;
    State.Main.Play.Sequence = Shown->Name;
    State.Main.Play.Time = Data.Time;
    State.Main.Length = LSetEditorLibrary::GetLength(Data, Editor);
    State.Main.Direction = Data.Choice.Direction;
    WCharacterWidget::Draw(Canvas, Editor, CAnimatorComponent(), Data.Merged, State, Place);

    // The first layer says whether the character is mirrored, as in the game
    CSpriteComponent First;
    const FSequencePicture* const Picture = LSetEditorLibrary::ShowSprite(Data, Editor, "", Data.Choice.Direction, 0.0f, First);
    const bool bRing = DrawRing(Canvas, Data, *Shown);
    if (Data.bBoxes && !bRing)
    {
        (void)DrawBoxes(Canvas, Data, *Shown, Place, Picture != nullptr && Picture->bMirror);
    }

    DrawWords(Canvas, Data, Editor, *Shown, LUILibrary::Scaled(RingRadius * 2.5f));
}

void WSetPreviewWidget::DrawWords(const WUICanvasWidget& Canvas, const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence, float Rest)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Edge = LUILibrary::Scaled(8.0f);
    const float Length = LSetEditorLibrary::GetLength(Data, Editor);
    const float Time = LMathLibrary::Min(Data.Time, Length);
    const int32 Frame = static_cast<int32>(LMathLibrary::Floor(LMathLibrary::Min(Data.Time, Length - 0.0001f) / LSetEditorLibrary::GetStep(Data, Editor) + 0.001f)) + 1;
    const FString Place = LSetEditorLibrary::IsModel(Data) ? FString() : FString::Format("frame {}  \xC2\xB7  ", Frame);
    Canvas.Text(FVector2(Edge, Edge), FString::Format("{}  \xC2\xB7  {}{:.2f} of {:.2f} s", Sequence.Name, Place, Time, Length), Colors.TextMuted);
    if (const FString Problem = LSetEditorLibrary::FindProblem(Data, Editor, Sequence); !Problem.IsEmpty())
    {
        (void)Canvas.TextWrapped(FVector2(Edge, Edge + LUILibrary::GetLineHeight(EUIFont::Text) * 1.3f), Canvas.GetSize().X - Edge * 2.0f - Rest, Problem, Colors.Warning);
    }
}

void WSetPreviewWidget::DrawBar(FSetEditorData& Data, IEditorContext& Editor)
{
    static constexpr FStringView SpeedNames[] = {"0.25\xC3\x97", "1\xC3\x97", "2\xC3\x97"};
    if (LUILibrary::IconButton(EUIIcon::ChevronLeft, "Previous Frame  (Left)"))
    {
        LSetEditorLibrary::StepBy(Data, Editor, -1);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(Data.bPlaying ? EUIIcon::Pause : EUIIcon::Play, Data.bPlaying ? "Pause  (Space)" : "Play  (Space)"))
    {
        LSetEditorLibrary::TogglePlay(Data, Editor);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::ChevronRight, "Next Frame  (Right)"))
    {
        LSetEditorLibrary::StepBy(Data, Editor, 1);
    }
    LUILibrary::SameLine();
    (void)LUILibrary::Segmented("SetEditor.Speed", SpeedNames, Data.Speed);
    LUILibrary::SameLine();
    if (LSetEditorLibrary::IsModel(Data))
    {
        (void)LUILibrary::Checkbox("Bones", Data.bBones);
        LUILibrary::Tooltip("Shows lines between the bones of the model");
        return;
    }
    (void)LUILibrary::Checkbox("Boxes", Data.bBoxes);
    LUILibrary::Tooltip("Shows the boxes of the sequence. Those that are not there at this time are faint");
}

FCharacterPlace WSetPreviewWidget::FindPlace(const FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence, FVector2 Size)
{
    FCharacterRoom Room;
    WCharacterWidget::Measure(Editor, Data.Merged, Sequence, Room);
    for (const FSequenceNotify& Notify : Sequence.Notifies)
    {
        if (const FBoxNotify* const Box = Notify.Value.Find<FBoxNotify>(); Box != nullptr && Data.bBoxes && Data.BoxHeld == 0)
        {
            Room.Include(FVector2(Box->Middle.X, -Box->Middle.Y), Box->Size * 0.5f);
            Room.Include(FVector2(-Box->Middle.X, -Box->Middle.Y), Box->Size * 0.5f);
        }
    }
    return WCharacterWidget::Fit(Room, Size);
}

bool WSetPreviewWidget::DrawBoxes(const WUICanvasWidget& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence, const FCharacterPlace& Place, bool bMirror)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float Side = bMirror ? -1.0f : 1.0f;
    const float Grip = LUILibrary::Scaled(GripSize);
    bool bHovered = false;
    for (int32 Index = 0; Index < Sequence.Notifies.Num(); ++Index)
    {
        const FSequenceNotify& Notify = Sequence.Notifies[Index];
        const FBoxNotify* const Box = Notify.Value.Find<FBoxNotify>();
        if (Box == nullptr)
        {
            continue;
        }
        const bool bChosen = Data.Choice.Part == ESetPart::Notify && Data.Choice.Notify == Index;
        const bool bNow = Data.Time >= Notify.Start && Data.Time <= Notify.Start + Notify.Length;
        const FVector2 Middle = Place.Origin + FVector2(Box->Middle.X * Side, -Box->Middle.Y) * Place.Scale;
        const FVector2 Half = Box->Size * (0.5f * Place.Scale);
        const FVector2 Min = Middle - Half;
        const FVector2 Max = Middle + Half;
        const FColor Color = bChosen ? Colors.Warning : Colors.Error;
        if (bNow || bChosen)
        {
            Canvas.FillRect(Min, Max, Color.WithAlpha(40));
        }
        Canvas.StrokeRect(Min, Max, bNow || bChosen ? Color : Color.WithAlpha(70), LUILibrary::Scaled(bChosen ? 1.5f : 1.0f));
        Canvas.Text(FVector2(Min.X, Min.Y - LUILibrary::GetLineHeight(EUIFont::Text)), Box->Name, bNow || bChosen ? Color : Color.WithAlpha(110));
        const bool bGrip = bChosen && LMathLibrary::Abs(Mouse.X - Max.X) <= Grip && LMathLibrary::Abs(Mouse.Y - Max.Y) <= Grip;
        const bool bInside = Mouse.X >= Min.X && Mouse.X <= Max.X && Mouse.Y >= Min.Y && Mouse.Y <= Max.Y;
        if (bChosen)
        {
            Canvas.FillRect(Max - FVector2(Grip, Grip), Max + FVector2(Grip, Grip), Color);
        }
        bHovered |= bGrip || bInside;
        if (Canvas.WasPressed() && Canvas.IsDragging(EUIMouseButton::Left) && (bGrip || bInside))
        {
            Data.BoxHeld = bGrip ? 2 : 1;
            FSetChoice Choice = Data.Choice;
            Choice.Part = ESetPart::Notify;
            Choice.Notify = Index;
            Data.Next = MoveTemp(Choice);
        }
    }

    // The chosen box follows the mouse on whole centimeters, or freely with Alt
    if (!Canvas.IsDragging(EUIMouseButton::Left))
    {
        Data.BoxHeld = 0;
    }
    const FVector2 By = Canvas.GetMouseDelta() * (1.0f / Place.Scale);
    if (Data.BoxHeld != 0 && Data.Choice.Part == ESetPart::Notify && (By.X != 0.0f || By.Y != 0.0f) && LSetEditorLibrary::MakeOwn(Data, true) != nullptr)
    {
        FSequenceNotify* const Own = LSetEditorLibrary::FindOwnNotify(Data);
        if (FBoxNotify* const Box = Own != nullptr ? Own->Value.Find<FBoxNotify>() : nullptr)
        {
            if (Data.BoxHeld == 1)
            {
                Box->Middle += FVector2(By.X * Side, -By.Y);
            }
            else
            {
                Box->Size = FVector2(LMathLibrary::Max(Box->Size.X + By.X * 2.0f, 1.0f), LMathLibrary::Max(Box->Size.Y + By.Y * 2.0f, 1.0f));
            }
            LSetEditorLibrary::MarkChanged(Data);
        }
    }
    return bHovered;
}

bool WSetPreviewWidget::DrawRing(const WUICanvasWidget& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence)
{
    if (Sequence.Directions < 2)
    {
        return false;
    }
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Radius = LUILibrary::Scaled(RingRadius);
    const FVector2 Middle = FVector2(Canvas.GetSize().X - Radius - LUILibrary::Scaled(14.0f), Radius + LUILibrary::Scaled(14.0f));
    const FVector2 Mouse = Canvas.GetMousePosition() - Middle;
    const bool bHovered = Canvas.IsHovered() && Mouse.Length() < Radius + LUILibrary::Scaled(8.0f);
    Canvas.FillCircle(Middle, Radius + LUILibrary::Scaled(6.0f), Colors.PanelHeader.WithAlpha(200));
    Canvas.StrokeCircle(Middle, Radius, bHovered ? Colors.TextMuted : Colors.Line, LUILibrary::Scaled(1.5f));
    int32 Nearest = 0;
    float NearestDistance = LMathLibrary::MaxFloat;
    for (int32 Direction = 0; Direction < Sequence.Directions; ++Direction)
    {
        const float Angle = LMathLibrary::DegreesToRadians(Sequence.FirstAngle + 360.0f * static_cast<float>(Direction) / static_cast<float>(Sequence.Directions));
        const FVector2 Way = FVector2(LMathLibrary::Cos(Angle), -LMathLibrary::Sin(Angle)) * Radius;
        const bool bShown = Direction == Data.Choice.Direction;
        if (bShown)
        {
            Canvas.Line(Middle, Middle + Way, Colors.Accent, LUILibrary::Scaled(2.0f));
        }
        Canvas.FillCircle(Middle + Way, LUILibrary::Scaled(bShown ? 5.0f : 3.0f), bShown ? Colors.Accent : Colors.TextMuted);
        if (const float Distance = (Mouse - Way).Length(); Distance < NearestDistance)
        {
            NearestDistance = Distance;
            Nearest = Direction;
        }
    }
    if (bHovered && Canvas.IsDragging(EUIMouseButton::Left) && Nearest != Data.Choice.Direction)
    {
        FSetChoice Choice = Data.Choice;
        Choice.Direction = Nearest;
        Data.Next = MoveTemp(Choice);
    }
    if (bHovered)
    {
        LUILibrary::Tooltip("Direction\nPress a dot, or drag around the ring, to turn the character.");
    }
    return bHovered;
}
