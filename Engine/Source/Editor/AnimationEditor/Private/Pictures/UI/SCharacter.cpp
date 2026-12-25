#include "Pictures/UI/SCharacter.h"

#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Library/FAnimatorPlays.h"
#include "Animators/MAnimators.h"
#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "EditorContext/MEditorContext.h"
#include "Pictures/UI/SPictures.h"
#include "Sprites/MSpriteSheets.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The room around the picture, in UI pixels
static constexpr float PictureMargin = 26.0f;

// How many moments of a round decide how large the picture is
static constexpr int32 Moments = 8;

void FCharacterRoom::Include(FVector2 Middle, FVector2 Half)
{
    Low = FVector2(FMath::Min(Low.X, Middle.X - Half.X), FMath::Min(Low.Y, Middle.Y - Half.Y));
    High = FVector2(FMath::Max(High.X, Middle.X + Half.X), FMath::Max(High.Y, Middle.Y + Half.Y));
}

void SCharacter::Measure(MEditorContext& Editor, const FAnimationSet& Set, const FAnimationSequence& Sequence, FCharacterRoom& Room)
{
    MSpriteSheets& Sheets = Editor.GetApplication().GetSubsystem<MSpriteSheets>();
    MAnimationSets& Sets = Editor.GetApplication().GetSubsystem<MAnimationSets>();
    for (const FString& Layer : FAnimationSets::GetLayerKeys(Set))
    {
        for (int32 Direction = 0; Direction < Sequence.Directions; ++Direction)
        {
            for (int32 Moment = 0; Moment < Moments; ++Moment)
            {
                FSpriteComponent Sprite;
                const float Share = static_cast<float>(Moment) / static_cast<float>(Moments);
                if (MAnimators::ShowLayer(FAnimatorComponent(), Set, Sequence, Layer, Direction, Share, Sets, Sprite) != nullptr)
                {
                    const FSpriteShape Shape = Sheets.FindShape(Sprite, FVector::One());
                    Room.Include(Shape.Middle, FVector2(FMath::Abs(Shape.Size.X), FMath::Abs(Shape.Size.Y)) * 0.5f);
                }
            }
        }
    }
}

FCharacterPlace SCharacter::Fit(const FCharacterRoom& Room, FVector2 Size)
{
    const float Margin = SUI::Scaled(PictureMargin);
    const FVector2 Needs = Room.High - Room.Low;
    FCharacterPlace Place;
    Place.Scale = FMath::Max(FMath::Min((Size.X - Margin * 2.0f) / Needs.X, (Size.Y - Margin * 2.0f) / Needs.Y), 0.01f);
    const FVector2 Origin = Size * 0.5f - (Room.Low + Room.High) * (0.5f * Place.Scale);
    Place.Origin = FVector2(FMath::Round(Origin.X), FMath::Round(Origin.Y));
    return Place;
}

void SCharacter::Draw(const SUICanvas& Canvas, MEditorContext& Editor, const FAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimatorStateComponent& Shown,
    const FCharacterPlace& Place)
{
    // From the back to the front, as the game orders them
    struct FLayer final
    {
        FSpriteComponent Sprite;
        int32 Order = 0;
    };
    MAnimationSets& Sets = Editor.GetApplication().GetSubsystem<MAnimationSets>();
    TArray<FLayer> Layers;
    const TArray<FString> Keys = FAnimationSets::GetLayerKeys(Set);
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        FLayer Layer;
        const FAnimatorPlay& Play = FAnimatorPlays::Find(Shown, Set, Keys[Index]);
        const FAnimationSequence* const Sequence = FAnimatorPlays::FindSequence(Set, Play);
        const FSequencePicture* const Picture =
            Sequence != nullptr ? MAnimators::ShowLayer(Animator, Set, *Sequence, Keys[Index], Play.Direction, FAnimatorPlays::GetShare(Play), Sets, Layer.Sprite) : nullptr;
        if (Picture != nullptr)
        {
            Layer.Order = Index > 0 ? FAnimationSets::GetPart(Set, Keys[Index], Picture) : 0;
            const int32 At = Layers.IndexOfByPredicate([&Layer](const FLayer& Other) { return Other.Order > Layer.Order; });
            Layers.Insert(MoveTemp(Layer), At == IndexNone ? Layers.Num() : At);
        }
    }
    for (const FLayer& Layer : Layers)
    {
        (void)SPictures::DrawSprite(Canvas, Editor.GetApplication(), Layer.Sprite, Place.Origin, Place.Scale);
    }
}
