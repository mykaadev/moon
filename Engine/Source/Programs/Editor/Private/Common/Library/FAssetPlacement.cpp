#include "Common/Library/FAssetPlacement.h"

#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetThumbnails.h"
#include "Components/Data/Components.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Data/FFlipbook.h"
#include "MEditor.h"
#include "Rendering/MTexture.h"
#include "Scenes/MSceneDocument.h"
#include "Transactions/MScopedTransaction.h"

bool FAssetPlacement::CanPlace(MEditor& Editor, const FAssetEntry& Entry)
{
    switch (Entry.Type)
    {
    case EAssetType::Texture:
        return true;
    case EAssetType::Flipbook:
        return Editor.GetApplication().GetAssets().FindFlipbook(Entry.Id) != nullptr;
    case EAssetType::Prefab:
        return !Editor.IsPlaying();
    case EAssetType::Scene:
        return !Editor.IsPlaying() && FPath::Normalize(Entry.SourcePath) != FPath::Normalize(Editor.GetScene().GetSceneFile());
    default:
        return false;
    }
}

bool FAssetPlacement::Place(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (!CanPlace(Editor, Entry))
    {
        return false;
    }
    switch (Entry.Type)
    {
    case EAssetType::Texture:
    {
        // As large as the texture, a centimeter for each pixel
        const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor.GetThumbnails(), Editor, Entry.Id);
        PlaceSprite(Editor, Entry, Location, Picture.IsValid() ? Picture->GetSize() : FVector2{100.0f, 100.0f}, nullptr);
        return true;
    }
    case EAssetType::Flipbook:
    {
        // A sprite of the flipbook's sheet, as large as one frame, that plays it
        const FFlipbook* const Flipbook = Editor.GetApplication().GetAssets().FindFlipbook(Entry.Id);
        const FAssetEntry* const Sheet = Editor.GetApplication().GetAssets().GetRegistry().Find(Flipbook->Texture);
        PlaceSprite(Editor, Sheet != nullptr ? *Sheet : Entry, Location, Flipbook->FrameSize, &Entry);
        return true;
    }
    default:
    {
        // A prefab or a scene, as an instance
        const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Location.X, Location.Y, Location.Z);
        const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", FPath::GetBaseFileName(Entry.SourcePath)), EChangeSource::Editor);
        return Editor.RunCommand("prefab.place", MCommandArguments().Set("prefab", Entry.Id.ToString()).Set("location", At)).IsSet();
    }
    }
}

const FAssetEntry* FAssetPlacement::FindDragged(MEditor& Editor, FStringView Payload)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    return Id.IsSet() ? Editor.GetApplication().GetAssets().GetRegistry().Find(Id.GetValue()) : nullptr;
}

void FAssetPlacement::PlaceSprite(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location, FVector2 Size, const FAssetEntry* Flipbook)
{
    // Named after the asset placed: the flipbook, or the texture
    const FString Name = FPath::GetBaseFileName(Flipbook != nullptr ? Flipbook->SourcePath : Entry.SourcePath);
    if (Editor.IsPlaying())
    {
        // The play world keeps no history: the components go straight on
        const MEntity Sprite = Editor.AddEntity(Location);
        Sprite.Get<FNameComponent>().Name = Name;
        Sprite.Add<FSpriteComponent>({.Texture = Entry.Id, .Size = Size});
        if (Flipbook != nullptr)
        {
            Sprite.Add<FFlipbookComponent>({.Flipbook = Flipbook->Id});
        }
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", Name), EChangeSource::Editor);
    const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", MCommandArguments().Set("name", Name).Set("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
    if (!Created.IsSet())
    {
        return;
    }
    const FString Reference = FWorldCommands::GetReference(Created->Entity);
    (void)Editor.RunCommand("component.add", MCommandArguments().Set("entity", Reference).Set("component", "Sprite"));
    (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Sprite.Texture").Set("value", FString::Format("\"{}\"", Entry.Id.ToString())));
    (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Sprite.Size").Set("value", FString::Format("[{}, {}]", Size.X, Size.Y)));
    if (Flipbook != nullptr)
    {
        (void)Editor.RunCommand("component.add", MCommandArguments().Set("entity", Reference).Set("component", "Flipbook"));
        (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Flipbook.Flipbook").Set("value", FString::Format("\"{}\"", Flipbook->Id.ToString())));
    }
}
