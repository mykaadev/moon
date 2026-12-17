#include "Thumbnails/Library/FAssetThumbnails.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MAudio.h"
#include "Audio/MSound.h"
#include "Components/Data/Components.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "Thumbnails/MAssetThumbnailsTool.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "World/FScenePlane.h"
#include "World/FWorldAssetTypes.h"

FAssetThumbnailView FAssetThumbnails::Describe(MEditor& Editor, const FAssetEntry& Entry)
{
    // The type's look: its icon in its color, on the color a sixth of the way from the panel header's dark; then a picture
    // of the asset itself where it has one
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
    const FColor Color = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : SUI::GetStyle().Colors.EntityOther;
    FAssetThumbnailView View;
    View.Color = Color;
    View.Background = FColor::Lerp(SUI::GetStyle().Colors.PanelHeader, Color, 0.16f);
    View.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    if (Entry.Type == FAssetsAssetTypes::Texture)
    {
        if (const TSharedPtr<MTexture> Picture = FindPicture(Editor, Entry.Id); Picture.IsValid())
        {
            View.PictureId = Picture->GetUITextureId();
            View.PictureSize = Picture->GetSize();
            View.bSharpPixels = Picture->HasSharpPixels();
        }
    }
    else if (Entry.Type == FWorldAssetTypes::Flipbook)
    {
        ShowFlipbook(Editor, Entry, View);
    }
    else if (Entry.Type == FAssetsAssetTypes::Mesh)
    {
        ShowDrawn(Editor, Entry, false, View);
    }
    else if (Entry.Type == FAssetsAssetTypes::Material)
    {
        // Its color fills the tile
        if (const FMaterial* const Material = Editor.GetApplication().GetSubsystem<MRenderAssets>().FindMaterialValues(Entry.Id))
        {
            View.Background = FColor(Material->Color.R, Material->Color.G, Material->Color.B, 255);
            View.Icon = EUIIcon::None;
        }
    }
    else if (Entry.Type == FWorldAssetTypes::Prefab)
    {
        // Sprites lay out flat; a prefab without them is drawn from its meshes, if it has any
        ShowPrefab(Editor, Entry, View);
        if (View.Parts.IsEmpty())
        {
            ShowDrawn(Editor, Entry, true, View);
        }
    }
    else if (Entry.Type == FAudioAssetTypes::Sound)
    {
        if (const TArray<float>* const Found = GetData(Editor).Waveforms.Find(Entry.Id))
        {
            View.Waveform = *Found;
        }
        else
        {
            const TSharedPtr<MSound> Sound = FindSound(Editor, Entry.Id);
            View.Waveform = GetData(Editor).Waveforms.Add(Entry.Id, Sound.IsValid() ? Sound->GetPeaks(40) : TArray<float>());
        }
    }
    return View;
}

TSharedPtr<MTexture> FAssetThumbnails::FindPicture(MEditor& Editor, FAssetId Id)
{
    FAssetThumbnailData& Data = GetData(Editor);
    if (const TSharedPtr<MTexture>* const Found = Data.Pictures.Find(Id))
    {
        return *Found;
    }
    TResult<TSharedPtr<MTexture>> Loaded = Editor.GetApplication().GetSubsystem<MRenderAssets>().LoadTexture(Id);
    return Data.Pictures.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MTexture>());
}

TSharedPtr<MSound> FAssetThumbnails::FindSound(MEditor& Editor, FAssetId Id)
{
    FAssetThumbnailData& Data = GetData(Editor);
    if (const TSharedPtr<MSound>* const Found = Data.Sounds.Find(Id))
    {
        return *Found;
    }
    TResult<TSharedPtr<MSound>> Loaded = Editor.GetApplication().GetSubsystem<MAudio>().LoadSound(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Id);
    return Data.Sounds.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MSound>());
}

void FAssetThumbnails::ForgetChanged(MEditor& Editor)
{
    FAssetThumbnailData& Data = GetData(Editor);
    for (const FFileChange& Change : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedFiles())
    {
        for (const FAssetEntry& Entry : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries())
        {
            if (Entry.Type == FAudioAssetTypes::Sound && FPath::Normalize(Entry.SourcePath) == Change.Path)
            {
                Data.Sounds.Remove(Entry.Id);
                Data.Waveforms.Remove(Entry.Id);
            }
        }
    }
}

void FAssetThumbnails::ShowFlipbook(MEditor& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    const FFlipbook* const Flipbook = Editor.GetApplication().GetSubsystem<MFlipbookLibrary>().FindFlipbook(Entry.Id);
    const TSharedPtr<MTexture> Sheet = Flipbook != nullptr ? FindPicture(Editor, Flipbook->Texture) : TSharedPtr<MTexture>();
    if (!Sheet.IsValid())
    {
        return;
    }
    const FVector2 SheetSize = Sheet->GetSize();
    const int32 Frame = FFlipbooks::GetFrameAt(*Flipbook, static_cast<float>(Editor.GetApplication().GetRunSeconds()));
    const FVector2 Position = FFlipbooks::GetFramePosition(*Flipbook, Frame);
    View.PictureId = Sheet->GetUITextureId();
    View.PictureSize = Flipbook->FrameSize;
    View.bSharpPixels = Sheet->HasSharpPixels();
    View.PictureUvMin = FVector2(Position.X / SheetSize.X, Position.Y / SheetSize.Y);
    View.PictureUvMax = FVector2((Position.X + Flipbook->FrameSize.X) / SheetSize.X, (Position.Y + Flipbook->FrameSize.Y) / SheetSize.Y);
}

void FAssetThumbnails::ShowPrefab(MEditor& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    MPrefabLibrary& Prefabs = Editor.GetApplication().GetSubsystem<MPrefabLibrary>();
    if (MWorld* const World = Prefabs.GetWorld(Entry.Id))
    {
        World->RefreshTransforms();
    }

    // Each shown sprite's box on the plane, with the screen's down as the plane's -Y; a prefab
    // whose sprites are all hidden until the game shows them, such as a flame, shows them anyway
    FVector2 Low = FVector2(FMath::MaxFloat, FMath::MaxFloat);
    FVector2 High = FVector2(-FMath::MaxFloat, -FMath::MaxFloat);
    TArray<FAssetPicturePart> Parts;
    const TArray<FString> Paths = Prefabs.GetPaths(Entry.Id);
    const bool bAnyShown = Paths.ContainsByPredicate([&Prefabs, &Entry](const FString& Path)
    {
        const MEntity Member = Prefabs.FindPath(Entry.Id, Path);
        return Member.IsValid() && Member.HasComponent<FSpriteComponent>() && Member.GetComponent<FSpriteComponent>().bVisible;
    });
    for (const FString& Path : Paths)
    {
        const MEntity Member = Prefabs.FindPath(Entry.Id, Path);
        const FSpriteComponent* const Sprite = Member.IsValid() ? Member.FindComponent<FSpriteComponent>() : nullptr;
        const FTransformComponent* const Transform = Member.IsValid() ? Member.FindComponent<FTransformComponent>() : nullptr;
        const TSharedPtr<MTexture> Picture =
            Sprite != nullptr && (Sprite->bVisible || !bAnyShown) && Transform != nullptr
            ? FindPicture(Editor, Sprite->Texture)
            : TSharedPtr<MTexture>();
        if (!Picture.IsValid())
        {
            continue;
        }
        const FVector2 Center = FScenePlane::Of(*Member.GetWorld()).ToPlane(Transform->World.Location);
        const FVector2 Half = FVector2(Sprite->Size.X * Transform->World.Scale.X * 0.5f, Sprite->Size.Y * Transform->World.Scale.Y * 0.5f);
        FAssetPicturePart Part;
        Part.PictureId = Picture->GetUITextureId();
        View.bSharpPixels |= Picture->HasSharpPixels();
        Part.Min = FVector2(Center.X - Half.X, -Center.Y - Half.Y);
        Part.Max = FVector2(Center.X + Half.X, -Center.Y + Half.Y);
        Part.Tint = Sprite->Tint;
        if (Sprite->RegionSize.X > 0.0f && Sprite->RegionSize.Y > 0.0f)
        {
            const FVector2 Whole = Picture->GetSize();
            Part.UvMin = FVector2(Sprite->RegionPosition.X / Whole.X, Sprite->RegionPosition.Y / Whole.Y);
            Part.UvMax = FVector2((Sprite->RegionPosition.X + Sprite->RegionSize.X) / Whole.X,
                (Sprite->RegionPosition.Y + Sprite->RegionSize.Y) / Whole.Y);
        }
        Low = FVector2(FMath::Min(Low.X, Part.Min.X), FMath::Min(Low.Y, Part.Min.Y));
        High = FVector2(FMath::Max(High.X, Part.Max.X), FMath::Max(High.Y, Part.Max.Y));
        Parts.Add(Part);
    }
    if (Parts.IsEmpty())
    {
        return;
    }

    // From the plane to the picture's box, from 0 to 1, keeping the prefab's shape
    const float Span = FMath::Max(FMath::Max(High.X - Low.X, High.Y - Low.Y), 1.0f);
    const FVector2 Offset = FVector2((Span - (High.X - Low.X)) * 0.5f, (Span - (High.Y - Low.Y)) * 0.5f);
    for (FAssetPicturePart& Part : Parts)
    {
        Part.Min = (Part.Min - Low + Offset) * (1.0f / Span);
        Part.Max = (Part.Max - Low + Offset) * (1.0f / Span);
    }
    View.Parts = MoveTemp(Parts);
}

void FAssetThumbnails::ShowDrawn(MEditor& Editor, const FAssetEntry& Entry, bool bPrefab, FAssetThumbnailView& View)
{
    if (const MTexture* const Picture = Editor.GetTool<MAssetThumbnailsTool>().FindDrawn(Entry.Id, bPrefab, View.Background))
    {
        View.PictureId = Picture->GetUITextureId();
        View.PictureSize = Picture->GetSize();
        View.bPictureOnTint = true;
    }
}

FAssetThumbnailData& FAssetThumbnails::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MAssetThumbnailsTool>().Data;
}
