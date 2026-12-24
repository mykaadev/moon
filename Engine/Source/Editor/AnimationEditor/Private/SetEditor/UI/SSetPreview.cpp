#include "SetEditor/UI/SSetPreview.h"

#include "AnimationSets/AnimationNotifies.h"
#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "EditorContext/MEditorContext.h"
#include "Pictures/UI/SPictures.h"
#include "SetEditor/Library/FSetEditor.h"
#include "Sprites/MSpriteSheets.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The room around the picture and the radius of the ring, in UI pixels
static constexpr float PictureMargin = 26.0f;
static constexpr float RingRadius = 30.0f;

// The side of the square that changes the size of a box, in UI pixels
static constexpr float GripSize = 5.0f;

// How many moments of a round decide how large the picture is
static constexpr int32 Moments = 8;

void SSetPreview::Draw(FSetEditorData& Data, MEditorContext& Editor, FVector2 Size)
{
    SUI::BeginRegion("SetEditor.Preview", Size, true);
    DrawBar(Data, Editor);
    DrawPicture(Data, Editor);
    SUI::EndRegion();
}

void SSetPreview::DrawPicture(FSetEditorData& Data, MEditorContext& Editor)
{
    const SUICanvas Canvas("SetEditor.Canvas", SUI::GetAvailableSize());
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Edge = SUI::Scaled(8.0f);
    const FAnimationSequence* const Shown = FSetEditor::FindShown(Data);
    if (Shown == nullptr)
    {
        Canvas.Text(FVector2(Edge, Edge), "Add a sequence on the left.", Colors.TextFaint);
        return;
    }
    const FPlace Place = FindPlace(Data, Editor, *Shown, Canvas.GetSize());
    const FVector2 Ground = FVector2(0.0f, Place.Origin.Y);
    Canvas.Line(Ground, FVector2(Canvas.GetSize().X, Ground.Y), Colors.Line);
    Canvas.Line(FVector2(Place.Origin.X, 0.0f), FVector2(Place.Origin.X, Canvas.GetSize().Y), Colors.Line.WithAlpha(120));
    DrawLayers(Canvas, Data, Editor, Place);

    // The first layer says whether the character is mirrored, as in the game
    FSpriteComponent First;
    const FSequencePicture* const Picture = FSetEditor::ShowSprite(Data, Editor, "", Data.Choice.Direction, 0.0f, First);
    const bool bRing = DrawRing(Canvas, Data, *Shown);
    if (Data.bBoxes && !bRing)
    {
        (void)DrawBoxes(Canvas, Data, *Shown, Place, Picture != nullptr && Picture->bMirror);
    }

    // Where it is, in words
    const float Length = FSetEditor::GetLength(Data, Editor);
    const int32 Frame = static_cast<int32>(FMath::Floor(FMath::Min(Data.Time, Length - 0.0001f) / FSetEditor::GetStep(Data, Editor) + 0.001f)) + 1;
    Canvas.Text(FVector2(Edge, Edge), FString::Format("{}  \xC2\xB7  frame {}  \xC2\xB7  {:.2f} of {:.2f} s", Shown->Name, Frame, FMath::Min(Data.Time, Length), Length), Colors.TextMuted);
    if (const FString Problem = FSetEditor::FindProblem(Data, Editor, *Shown); !Problem.IsEmpty())
    {
        (void)Canvas.TextWrapped(FVector2(Edge, Edge + SUI::GetLineHeight(EUIFont::Text) * 1.3f), Canvas.GetSize().X - Edge * 2.0f - SUI::Scaled(RingRadius * 2.5f), Problem, Colors.Warning);
    }
}

void SSetPreview::DrawBar(FSetEditorData& Data, MEditorContext& Editor)
{
    static constexpr FStringView SpeedNames[] = {"0.25\xC3\x97", "1\xC3\x97", "2\xC3\x97"};
    if (SUI::IconButton(EUIIcon::ChevronLeft, "Previous Frame  (Left)"))
    {
        FSetEditor::StepBy(Data, Editor, -1);
    }
    SUI::SameLine();
    if (SUI::IconButton(Data.bPlaying ? EUIIcon::Pause : EUIIcon::Play, Data.bPlaying ? "Pause  (Space)" : "Play  (Space)"))
    {
        FSetEditor::TogglePlay(Data, Editor);
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::ChevronRight, "Next Frame  (Right)"))
    {
        FSetEditor::StepBy(Data, Editor, 1);
    }
    SUI::SameLine();
    (void)SUI::Segmented("SetEditor.Speed", SpeedNames, Data.Speed);
    SUI::SameLine();
    (void)SUI::Checkbox("Boxes", Data.bBoxes);
    SUI::Tooltip("Shows the boxes of the sequence. Those that are not there at this time are faint");
}

SSetPreview::FPlace SSetPreview::FindPlace(const FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence, FVector2 Size)
{
    MSpriteSheets& Sheets = Editor.GetApplication().GetSubsystem<MSpriteSheets>();
    FVector2 Low = FVector2(-1.0f, -1.0f);
    FVector2 High = FVector2(1.0f, 1.0f);
    const auto Include = [&Low, &High](FVector2 Middle, FVector2 Half)
    {
        Low = FVector2(FMath::Min(Low.X, Middle.X - Half.X), FMath::Min(Low.Y, Middle.Y - Half.Y));
        High = FVector2(FMath::Max(High.X, Middle.X + Half.X), FMath::Max(High.Y, Middle.Y + Half.Y));
    };
    for (const FString& Layer : FSetEditor::GetLayerKeys(Data.Merged))
    {
        for (int32 Direction = 0; Direction < Sequence.Directions; ++Direction)
        {
            for (int32 Moment = 0; Moment < Moments; ++Moment)
            {
                FSpriteComponent Sprite;
                if (FSetEditor::ShowSprite(Data, Editor, Layer, Direction, static_cast<float>(Moment) / static_cast<float>(Moments), Sprite) != nullptr)
                {
                    const FSpriteShape Shape = Sheets.FindShape(Sprite, FVector::One());
                    Include(Shape.Middle, FVector2(FMath::Abs(Shape.Size.X), FMath::Abs(Shape.Size.Y)) * 0.5f);
                }
            }
        }
    }
    for (const FSequenceNotify& Notify : Sequence.Notifies)
    {
        if (const FBoxNotify* const Box = Notify.Value.Find<FBoxNotify>(); Box != nullptr && Data.bBoxes && Data.BoxHeld == 0)
        {
            Include(FVector2(Box->Middle.X, -Box->Middle.Y), Box->Size * 0.5f);
            Include(FVector2(-Box->Middle.X, -Box->Middle.Y), Box->Size * 0.5f);
        }
    }
    const float Margin = SUI::Scaled(PictureMargin);
    FPlace Place;
    Place.Scale = FMath::Max(FMath::Min((Size.X - Margin * 2.0f) / (High.X - Low.X), (Size.Y - Margin * 2.0f) / (High.Y - Low.Y)), 0.01f);
    const FVector2 Origin = Size * 0.5f - (Low + High) * (0.5f * Place.Scale);
    Place.Origin = FVector2(FMath::Round(Origin.X), FMath::Round(Origin.Y));
    return Place;
}

void SSetPreview::DrawLayers(const SUICanvas& Canvas, const FSetEditorData& Data, MEditorContext& Editor, const FPlace& Place)
{
    // From the back to the front, as the game orders them
    struct FLayer final
    {
        FSpriteComponent Sprite;
        int32 Order = 0;
    };
    TArray<FLayer> Layers;
    const TArray<FString> Keys = FSetEditor::GetLayerKeys(Data.Merged);
    const float Share = FMath::Min(Data.Time / FSetEditor::GetLength(Data, Editor), 1.0f);
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        FLayer Layer;
        if (const FSequencePicture* const Picture = FSetEditor::ShowSprite(Data, Editor, Keys[Index], Data.Choice.Direction, Share, Layer.Sprite))
        {
            Layer.Order = Index + Picture->Order;
            const int32 At = Layers.IndexOfByPredicate([&Layer](const FLayer& Other) { return Other.Order > Layer.Order; });
            Layers.Insert(MoveTemp(Layer), At == IndexNone ? Layers.Num() : At);
        }
    }
    for (const FLayer& Layer : Layers)
    {
        (void)SPictures::DrawSprite(Canvas, Editor.GetApplication(), Layer.Sprite, Place.Origin, Place.Scale);
    }
}

bool SSetPreview::DrawBoxes(const SUICanvas& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence, const FPlace& Place, bool bMirror)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float Side = bMirror ? -1.0f : 1.0f;
    const float Grip = SUI::Scaled(GripSize);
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
        Canvas.StrokeRect(Min, Max, bNow || bChosen ? Color : Color.WithAlpha(70), SUI::Scaled(bChosen ? 1.5f : 1.0f));
        Canvas.Text(FVector2(Min.X, Min.Y - SUI::GetLineHeight(EUIFont::Text)), Box->Name, bNow || bChosen ? Color : Color.WithAlpha(110));
        const bool bGrip = bChosen && FMath::Abs(Mouse.X - Max.X) <= Grip && FMath::Abs(Mouse.Y - Max.Y) <= Grip;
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
    if (Data.BoxHeld != 0 && Data.Choice.Part == ESetPart::Notify && (By.X != 0.0f || By.Y != 0.0f) && FSetEditor::MakeOwn(Data, true) != nullptr)
    {
        FSequenceNotify* const Own = FSetEditor::FindOwnNotify(Data);
        if (FBoxNotify* const Box = Own != nullptr ? Own->Value.Find<FBoxNotify>() : nullptr)
        {
            if (Data.BoxHeld == 1)
            {
                Box->Middle += FVector2(By.X * Side, -By.Y);
            }
            else
            {
                Box->Size = FVector2(FMath::Max(Box->Size.X + By.X * 2.0f, 1.0f), FMath::Max(Box->Size.Y + By.Y * 2.0f, 1.0f));
            }
            FSetEditor::MarkChanged(Data);
        }
    }
    return bHovered;
}

bool SSetPreview::DrawRing(const SUICanvas& Canvas, FSetEditorData& Data, const FAnimationSequence& Sequence)
{
    if (Sequence.Directions < 2)
    {
        return false;
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Radius = SUI::Scaled(RingRadius);
    const FVector2 Middle = FVector2(Canvas.GetSize().X - Radius - SUI::Scaled(14.0f), Radius + SUI::Scaled(14.0f));
    const FVector2 Mouse = Canvas.GetMousePosition() - Middle;
    const bool bHovered = Canvas.IsHovered() && Mouse.Length() < Radius + SUI::Scaled(8.0f);
    Canvas.FillCircle(Middle, Radius + SUI::Scaled(6.0f), Colors.PanelHeader.WithAlpha(200));
    Canvas.StrokeCircle(Middle, Radius, bHovered ? Colors.TextMuted : Colors.Line, SUI::Scaled(1.5f));
    int32 Nearest = 0;
    float NearestDistance = FMath::MaxFloat;
    for (int32 Direction = 0; Direction < Sequence.Directions; ++Direction)
    {
        const float Angle = FMath::DegreesToRadians(Sequence.FirstAngle + 360.0f * static_cast<float>(Direction) / static_cast<float>(Sequence.Directions));
        const FVector2 Way = FVector2(FMath::Cos(Angle), -FMath::Sin(Angle)) * Radius;
        const bool bShown = Direction == Data.Choice.Direction;
        if (bShown)
        {
            Canvas.Line(Middle, Middle + Way, Colors.Accent, SUI::Scaled(2.0f));
        }
        Canvas.FillCircle(Middle + Way, SUI::Scaled(bShown ? 5.0f : 3.0f), bShown ? Colors.Accent : Colors.TextMuted);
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
        SUI::Tooltip("Direction\nPress a dot, or drag around the ring, to turn the character.");
    }
    return bHovered;
}
