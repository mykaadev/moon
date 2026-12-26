#include "AnimationEditor/Pictures/Widgets/WCharacterWidget.h"

#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "Animation/Animators/Libraries/LAnimatorPlaysLibrary.h"
#include "Animation/Animators/Subsystems/SAnimatorsSubsystem.h"
#include "Application/Objects/MApplication.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

// The room around the picture, in UI pixels
static constexpr float PictureMargin = 26.0f;

// How many moments of a round decide how large the picture is
static constexpr int32 Moments = 8;

void FCharacterRoom::Include(FVector2 Middle, FVector2 Half)
{
    Low = FVector2(LMathLibrary::Min(Low.X, Middle.X - Half.X), LMathLibrary::Min(Low.Y, Middle.Y - Half.Y));
    High = FVector2(LMathLibrary::Max(High.X, Middle.X + Half.X), LMathLibrary::Max(High.Y, Middle.Y + Half.Y));
}

void WCharacterWidget::Measure(IEditorContext& Editor, const FAnimationSet& Set, const FAnimationSequence& Sequence, FCharacterRoom& Room)
{
    SSpriteSheetsSubsystem& Sheets = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>();
    SAnimationSetsSubsystem& Sets = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>();
    for (const FString& Layer : LAnimationSetsLibrary::GetLayerKeys(Set))
    {
        for (int32 Direction = 0; Direction < Sequence.Directions; ++Direction)
        {
            for (int32 Moment = 0; Moment < Moments; ++Moment)
            {
                CSpriteComponent Sprite;
                const float Share = static_cast<float>(Moment) / static_cast<float>(Moments);
                if (SAnimatorsSubsystem::ShowLayer(CAnimatorComponent(), Set, Sequence, Layer, Direction, Share, Sets, Sprite) != nullptr)
                {
                    const FSpriteShape Shape = Sheets.FindShape(Sprite, FVector::One());
                    Room.Include(Shape.Middle, FVector2(LMathLibrary::Abs(Shape.Size.X), LMathLibrary::Abs(Shape.Size.Y)) * 0.5f);
                }
            }
        }
    }
}

FCharacterPlace WCharacterWidget::Fit(const FCharacterRoom& Room, FVector2 Size)
{
    const float Margin = LUILibrary::Scaled(PictureMargin);
    const FVector2 Needs = Room.High - Room.Low;
    FCharacterPlace Place;
    Place.Scale = LMathLibrary::Max(LMathLibrary::Min((Size.X - Margin * 2.0f) / Needs.X, (Size.Y - Margin * 2.0f) / Needs.Y), 0.01f);
    const FVector2 Origin = Size * 0.5f - (Room.Low + Room.High) * (0.5f * Place.Scale);
    Place.Origin = FVector2(LMathLibrary::Round(Origin.X), LMathLibrary::Round(Origin.Y));
    return Place;
}

void WCharacterWidget::Draw(const WUICanvasWidget& Canvas, IEditorContext& Editor, const CAnimatorComponent& Animator, const FAnimationSet& Set, const CAnimatorStateComponent& Shown,
    const FCharacterPlace& Place)
{
    // From the back to the front, as the game orders them
    struct FLayer final
    {
        CSpriteComponent Sprite;
        int32 Order = 0;
    };
    SAnimationSetsSubsystem& Sets = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>();
    TArray<FLayer> Layers;
    const TArray<FString> Keys = LAnimationSetsLibrary::GetLayerKeys(Set);
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        FLayer Layer;
        const FAnimatorPlay& Play = LAnimatorPlaysLibrary::Find(Shown, Set, Keys[Index]);
        const FAnimationSequence* const Sequence = LAnimatorPlaysLibrary::FindSequence(Set, Play);
        const FSequencePicture* const Picture =
            Sequence != nullptr ? SAnimatorsSubsystem::ShowLayer(Animator, Set, *Sequence, Keys[Index], Play.Direction, LAnimatorPlaysLibrary::GetShare(Play), Sets, Layer.Sprite) : nullptr;
        if (Picture != nullptr)
        {
            Layer.Order = Index > 0 ? LAnimationSetsLibrary::GetPart(Set, Keys[Index], Picture) : 0;
            const int32 At = Layers.IndexOfByPredicate([&Layer](const FLayer& Other) { return Other.Order > Layer.Order; });
            Layers.Insert(MoveTemp(Layer), At == IndexNone ? Layers.Num() : At);
        }
    }
    for (const FLayer& Layer : Layers)
    {
        (void)WPicturesWidget::DrawSprite(Canvas, Editor.GetApplication(), Layer.Sprite, Place.Origin, Place.Scale);
    }
}
