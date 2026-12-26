#include "AnimationEditor/Libraries/LAnimationAssetsLibrary.h"

#include "Animation/AnimationGraphs/Types/FAnimationGraph.h"
#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Subsystems/SAnimatorsSubsystem.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EditorFramework/Thumbnails/Types/ThumbnailsTypes.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "World/Components/CSpriteComponent.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Objects/MWorld.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

TOptional<FPlacedEntity> LAnimationAssetsLibrary::GetPlaced(IEditorContext& Editor, const FAssetEntry& Entry)
{
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Entry.Id);
    if (Set == nullptr)
    {
        return {};
    }
    FPlacedEntity Character = MakeCharacter(MAssetRegistry::GetDisplayName(Entry), *Set);
    Character.SetText("Animator.Set", Entry.Id.ToString());
    return Character;
}

TOptional<FPlacedEntity> LAnimationAssetsLibrary::GetPlacedGraph(IEditorContext& Editor, const FAssetEntry& Entry)
{
    const FAnimationGraph* const Graph = Editor.GetApplication().GetSubsystem<SDataLibrarySubsystem>().Find<FAnimationGraph>(Entry.Id);
    if (Graph == nullptr)
    {
        return {};
    }

    // One without a set is placed too, as its Animator can have the set
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Graph->Set);
    FPlacedEntity Character = MakeCharacter(MAssetRegistry::GetDisplayName(Entry), Set != nullptr ? *Set : FAnimationSet());
    Character.SetText("Animator.Graph", Entry.Id.ToString());
    return Character;
}

FPlacedEntity LAnimationAssetsLibrary::MakeCharacter(FStringView Name, const FAnimationSet& Set)
{
    FPlacedEntity Character;
    Character.Name = FString(Name);
    if (Set.Model.IsValid())
    {
        Character.AddComponent("StaticMesh");
        Character.SetText("StaticMesh.Mesh", Set.Model.ToString());
        Character.AddComponent("Animator");
        return Character;
    }
    Character.AddComponent("Sprite");
    Character.SetValue("Sprite.bSizeFromPiece", "true");
    Character.AddComponent("Animator");
    for (int32 Index = 1; Index < Set.Layers.Num(); ++Index)
    {
        FPlacedEntity& Layer = Character.Children.Emplace();
        Layer.Name = Set.Layers[Index];
        Layer.AddComponent("Sprite");
        Layer.SetValue("Sprite.bSizeFromPiece", "true");
        Layer.AddComponent("AnimationLayer");
        Layer.SetText("AnimationLayer.Layer", Set.Layers[Index]);
    }
    return Character;
}

void LAnimationAssetsLibrary::Describe(IEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    if (const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Entry.Id))
    {
        DescribeSet(Editor, *Set, View);
    }
}

void LAnimationAssetsLibrary::DescribeGraph(IEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    const FAnimationGraph* const Graph = Editor.GetApplication().GetSubsystem<SDataLibrarySubsystem>().Find<FAnimationGraph>(Entry.Id);
    if (const FAnimationSet* const Set = Graph != nullptr ? Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Graph->Set) : nullptr)
    {
        DescribeSet(Editor, *Set, View);
    }
}

void LAnimationAssetsLibrary::DescribeSet(IEditorContext& Editor, const FAnimationSet& Set, FAssetThumbnailView& View)
{
    if (Set.Model.IsValid())
    {
        View.PictureOf = Set.Model;
        return;
    }
    SAnimationSetsSubsystem& Sets = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>();
    CSpriteComponent Sprite;
    if (Set.Sequences.IsEmpty() || SAnimatorsSubsystem::ShowLayer(CAnimatorComponent(), Set, Set.Sequences[0], "", 0, 0.0f, Sets, Sprite) == nullptr)
    {
        return;
    }
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    Assets.RequestTexture(Sprite.Texture);
    const TSharedPtr<ATextureAsset> Texture = Assets.FindTexture(Sprite.Texture);
    const FSpritePiece* const Piece = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindPiece(Sprite.Texture, Sprite.Piece);
    if (!Texture.IsValid() || Piece == nullptr)
    {
        return;
    }
    const FVector2 Whole = Texture->GetSize();
    View.PictureId = Texture->GetUITextureId();
    View.PictureSize = Piece->Size;
    View.bSharpPixels = Texture->HasSharpPixels();
    View.PictureUvMin = FVector2(Piece->Position.X / Whole.X, Piece->Position.Y / Whole.Y);
    View.PictureUvMax = FVector2((Piece->Position.X + Piece->Size.X) / Whole.X, (Piece->Position.Y + Piece->Size.Y) / Whole.Y);
}

TOptional<TArray<FString>> LAnimationAssetsLibrary::GetSequences(IEditorContext& Editor, const FPropertyRowView& Row)
{
    if (Row.Struct != &LReflectionLibrary::GetStruct<CAnimatorComponent>() || Row.Object == nullptr)
    {
        return {};
    }
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(static_cast<const CAnimatorComponent*>(Row.Object)->Set);
    if (Set == nullptr)
    {
        return {};
    }
    TArray<FString> Names;
    for (const FAnimationSequence& Sequence : Set->Sequences)
    {
        Names.Add(Sequence.Name);
    }
    return Names;
}

TOptional<TArray<FString>> LAnimationAssetsLibrary::GetLayers(IEditorContext& Editor, const FPropertyRowView&)
{
    const FEntity Selected = Editor.GetSelection();
    const CAnimatorComponent* Animator = Selected.IsValid() ? Selected.FindComponent<CAnimatorComponent>() : nullptr;
    if (Animator == nullptr && Selected.IsValid() && Selected.GetParent().IsValid())
    {
        Animator = Selected.GetParent().FindComponent<CAnimatorComponent>();
    }
    const FAnimationSet* const Set = Animator != nullptr ? Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Animator->Set) : nullptr;
    return Set != nullptr && !Set->Layers.IsEmpty() ? TOptional<TArray<FString>>(Set->Layers) : TOptional<TArray<FString>>();
}
