#include "Library/FAnimationAssets.h"

#include "AnimationGraphs/Data/FAnimationGraph.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/MAnimators.h"
#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "DataFiles/MDataLibrary.h"
#include "EditorContext/MEditorContext.h"
#include "Properties/PropertiesTypes.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "Sprites/MSpriteSheets.h"
#include "Thumbnails/ThumbnailsTypes.h"
#include "World/MWorld.h"

TOptional<FPlacedEntity> FAnimationAssets::GetPlaced(MEditorContext& Editor, const FAssetEntry& Entry)
{
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Entry.Id);
    if (Set == nullptr)
    {
        return {};
    }
    FPlacedEntity Character = MakeCharacter(MAssetRegistry::GetDisplayName(Entry), *Set);
    Character.SetText("Animator.Set", Entry.Id.ToString());
    return Character;
}

TOptional<FPlacedEntity> FAnimationAssets::GetPlacedGraph(MEditorContext& Editor, const FAssetEntry& Entry)
{
    const FAnimationGraph* const Graph = Editor.GetApplication().GetSubsystem<MDataLibrary>().Find<FAnimationGraph>(Entry.Id);
    if (Graph == nullptr)
    {
        return {};
    }

    // One without a set is placed too, as its Animator can have the set
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Graph->Set);
    FPlacedEntity Character = MakeCharacter(MAssetRegistry::GetDisplayName(Entry), Set != nullptr ? *Set : FAnimationSet());
    Character.SetText("Animator.Graph", Entry.Id.ToString());
    return Character;
}

FPlacedEntity FAnimationAssets::MakeCharacter(FStringView Name, const FAnimationSet& Set)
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

void FAnimationAssets::Describe(MEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    if (const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Entry.Id))
    {
        DescribeSet(Editor, *Set, View);
    }
}

void FAnimationAssets::DescribeGraph(MEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    const FAnimationGraph* const Graph = Editor.GetApplication().GetSubsystem<MDataLibrary>().Find<FAnimationGraph>(Entry.Id);
    if (const FAnimationSet* const Set = Graph != nullptr ? Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Graph->Set) : nullptr)
    {
        DescribeSet(Editor, *Set, View);
    }
}

void FAnimationAssets::DescribeSet(MEditorContext& Editor, const FAnimationSet& Set, FAssetThumbnailView& View)
{
    if (Set.Model.IsValid())
    {
        View.PictureOf = Set.Model;
        return;
    }
    MAnimationSets& Sets = Editor.GetApplication().GetSubsystem<MAnimationSets>();
    FSpriteComponent Sprite;
    if (Set.Sequences.IsEmpty() || MAnimators::ShowLayer(FAnimatorComponent(), Set, Set.Sequences[0], "", 0, 0.0f, Sets, Sprite) == nullptr)
    {
        return;
    }
    MRenderAssets& Assets = Editor.GetApplication().GetSubsystem<MRenderAssets>();
    Assets.RequestTexture(Sprite.Texture);
    const TSharedPtr<MTexture> Texture = Assets.FindTexture(Sprite.Texture);
    const FSpritePiece* const Piece = Editor.GetApplication().GetSubsystem<MSpriteSheets>().FindPiece(Sprite.Texture, Sprite.Piece);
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

TOptional<TArray<FString>> FAnimationAssets::GetSequences(MEditorContext& Editor, const FPropertyRowView& Row)
{
    if (Row.Struct != &FReflection::GetStruct<FAnimatorComponent>() || Row.Object == nullptr)
    {
        return {};
    }
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(static_cast<const FAnimatorComponent*>(Row.Object)->Set);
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

TOptional<TArray<FString>> FAnimationAssets::GetLayers(MEditorContext& Editor, const FPropertyRowView&)
{
    const MEntity Selected = Editor.GetSelection();
    const FAnimatorComponent* Animator = Selected.IsValid() ? Selected.FindComponent<FAnimatorComponent>() : nullptr;
    if (Animator == nullptr && Selected.IsValid() && Selected.GetParent().IsValid())
    {
        Animator = Selected.GetParent().FindComponent<FAnimatorComponent>();
    }
    const FAnimationSet* const Set = Animator != nullptr ? Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Animator->Set) : nullptr;
    return Set != nullptr && !Set->Layers.IsEmpty() ? TOptional<TArray<FString>>(Set->Layers) : TOptional<TArray<FString>>();
}
