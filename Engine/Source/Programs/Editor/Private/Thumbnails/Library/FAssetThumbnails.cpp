#include "Thumbnails/Library/FAssetThumbnails.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/FAudioAssetTypes.h"
#include "Audio/MAudio.h"
#include "Audio/MSound.h"
#include "Components/Data/Components.h"
#include "EditorRegistries/MAssetEditors.h"
#include "FileSystem/FileSystemTypes.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "Jobs/MJobSystem.h"
#include "MEditor.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "Sprites/MSpriteSheets.h"
#include "Thumbnails/MAssetThumbnailsTool.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "World/FScenePlane.h"
#include "World/FWorldAssetTypes.h"

/** How many bars the waveform of a sound has */
static constexpr int32 WaveformBars = 40;

FAssetThumbnailView FAssetThumbnails::Describe(MEditor& Editor, const FAssetEntry& Entry)
{
    // The type's look: its icon in its color on a dark tint, then the asset's own picture
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
    const FColor Color = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : SUI::GetStyle().Colors.EntityOther;
    FAssetThumbnailView View;
    View.Color = Color;
    View.Background = FColor::Lerp(SUI::GetStyle().Colors.PanelHeader, Color, 0.16f);
    View.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    if (Entry.Type == FAssetsAssetTypes::Texture)
    {
        if (const TSharedPtr<MTexture> Picture = RequestPicture(Editor, Entry.Id); Picture.IsValid())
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
        if (!ShowPrefab(Editor, Entry, View))
        {
            ShowDrawn(Editor, Entry, true, View);
        }
    }
    else if (Entry.Type == FAudioAssetTypes::Sound)
    {
        View.Waveform = FindWaveform(Editor, Entry);
    }
    else if (const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditors>().FindDesc(Entry.Type); Desc != nullptr && Desc->Describe.IsSet())
    {
        Desc->Describe(Editor, Entry, View);
        const FAssetEntry* const Other = View.PictureOf.IsValid() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(View.PictureOf) : nullptr;
        if (Other != nullptr && Other->Type == FAssetsAssetTypes::Mesh)
        {
            ShowDrawn(Editor, *Other, false, View);
        }
    }
    return View;
}

TSharedPtr<MTexture> FAssetThumbnails::RequestPicture(MEditor& Editor, FAssetId Id)
{
    if (!Id.IsValid())
    {
        return nullptr;
    }
    MRenderAssets& Assets = Editor.GetApplication().GetSubsystem<MRenderAssets>();
    Assets.RequestTexture(Id);
    return Assets.FindTexture(Id);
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
    if (const TSharedPtr<MSound>* const Found = Data.Sounds.Find(Id); Found != nullptr && !Found->IsValid())
    {
        return nullptr;
    }

    // One that is held costs nothing to load again, and fails once a worker found it damaged
    TResult<TSharedPtr<MSound>> Loaded = Editor.GetApplication().GetSubsystem<MAudio>().LoadSound(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Id);
    return Data.Sounds.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MSound>());
}

TArray<float> FAssetThumbnails::FindWaveform(MEditor& Editor, const FAssetEntry& Entry)
{
    FAssetThumbnailData& Data = GetData(Editor);
    if (const FAssetWaveform* const Found = Data.Waveforms.Find(Entry.Id))
    {
        return MJobSystem::IsDone(Found->Job) ? *Found->Bars : TArray<float>();
    }

    // The worker lets go of the sound itself, as a tile needs only its bars
    FAssetWaveform Waveform;
    Waveform.Bars = MakeShared<TArray<float>>();
    Waveform.Job = Editor.GetApplication().GetSubsystem<MJobSystem>().Start(1, 1, [Bars = Waveform.Bars, File = Entry.File](int32, int32, int32)
    {
        if (const TResult<TUniquePtr<MSound>> Sound = MSound::Load(File); Sound.IsOk())
        {
            *Bars = Sound.GetValue()->GetPeaks(WaveformBars);
        }
    });
    Data.Waveforms.Add(Entry.Id, MoveTemp(Waveform));
    return {};
}

bool FAssetThumbnails::IsLoading(const MEditor& Editor)
{
    for (const auto& [Id, Waveform] : GetData(Editor).Waveforms)
    {
        if (!MJobSystem::IsDone(Waveform.Job))
        {
            return true;
        }
    }
    return false;
}

void FAssetThumbnails::ForgetChanged(MEditor& Editor)
{
    FAssetThumbnailData& Data = GetData(Editor);
    for (const FAssetId Id : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets())
    {
        Data.Sounds.Remove(Id);
        Data.Waveforms.Remove(Id);

        // A texture that loaded takes the new picture by itself
        if (const TSharedPtr<MTexture>* const Found = Data.Pictures.Find(Id); Found != nullptr && !Found->IsValid())
        {
            Data.Pictures.Remove(Id);
        }
    }
}

void FAssetThumbnails::ShowFlipbook(MEditor& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    const FFlipbook* const Flipbook = Editor.GetApplication().GetSubsystem<MFlipbookLibrary>().FindFlipbook(Entry.Id);
    const TSharedPtr<MTexture> Sheet = Flipbook != nullptr ? RequestPicture(Editor, Flipbook->Texture) : TSharedPtr<MTexture>();
    if (!Sheet.IsValid())
    {
        return;
    }
    const int32 Frame = FFlipbooks::GetFrameAt(*Flipbook, static_cast<float>(Editor.GetApplication().GetRunSeconds()));
    const FSpritePiece* const Piece = Frame != IndexNone
        ? Editor.GetApplication().GetSubsystem<MSpriteSheets>().FindPiece(Flipbook->Texture, Flipbook->Frames[Frame].Piece)
        : nullptr;
    if (Piece == nullptr)
    {
        return;
    }
    const FVector2 SheetSize = Sheet->GetSize();
    View.PictureId = Sheet->GetUITextureId();
    View.PictureSize = Piece->Size;
    View.bSharpPixels = Sheet->HasSharpPixels();
    View.PictureUvMin = FVector2(Piece->Position.X / SheetSize.X, Piece->Position.Y / SheetSize.Y);
    View.PictureUvMax = FVector2((Piece->Position.X + Piece->Size.X) / SheetSize.X, (Piece->Position.Y + Piece->Size.Y) / SheetSize.Y);
}

bool FAssetThumbnails::ShowPrefab(MEditor& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    MPrefabLibrary& Prefabs = Editor.GetApplication().GetSubsystem<MPrefabLibrary>();
    if (MWorld* const World = Prefabs.GetWorld(Entry.Id))
    {
        World->RefreshTransforms();
    }

    // Each shown sprite's box on the plane; a prefab with all sprites hidden is shown anyway
    FVector2 Low = FVector2(FMath::MaxFloat, FMath::MaxFloat);
    FVector2 High = FVector2(-FMath::MaxFloat, -FMath::MaxFloat);
    TArray<FAssetPicturePart> Parts;
    bool bLoading = false;
    MRenderAssets& Assets = Editor.GetApplication().GetSubsystem<MRenderAssets>();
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
        if (Sprite == nullptr || (!Sprite->bVisible && bAnyShown) || Transform == nullptr || !Sprite->Texture.IsValid())
        {
            continue;
        }
        bLoading = Assets.RequestTexture(Sprite->Texture) || bLoading;
        const TSharedPtr<MTexture> Picture = Assets.FindTexture(Sprite->Texture);
        if (!Picture.IsValid())
        {
            continue;
        }
        const FSpriteShape Shape = Editor.GetApplication().GetSubsystem<MSpriteSheets>().FindShape(*Sprite, Transform->World.Scale);
        const FSpritePiece* const Piece = Shape.Piece;
        const FVector2 Center = FScenePlane::Of(*Member.GetWorld()).ToPlane(Transform->World.Location) + FVector2(Shape.Middle.X, -Shape.Middle.Y);
        const FVector2 Half = FVector2(FMath::Abs(Shape.Size.X) * 0.5f, FMath::Abs(Shape.Size.Y) * 0.5f);
        FAssetPicturePart Part;
        Part.PictureId = Picture->GetUITextureId();
        View.bSharpPixels |= Picture->HasSharpPixels();
        Part.Min = FVector2(Center.X - Half.X, -Center.Y - Half.Y);
        Part.Max = FVector2(Center.X + Half.X, -Center.Y + Half.Y);
        Part.Tint = Sprite->Tint;
        if (Piece != nullptr)
        {
            const FVector2 Whole = Picture->GetSize();
            Part.UvMin = FVector2(Piece->Position.X / Whole.X, Piece->Position.Y / Whole.Y);
            Part.UvMax = FVector2((Piece->Position.X + Piece->Size.X) / Whole.X, (Piece->Position.Y + Piece->Size.Y) / Whole.Y);
        }

        // A mirrored sprite reads its picture from the other side
        if (Shape.Size.X < 0.0f)
        {
            Swap(Part.UvMin.X, Part.UvMax.X);
        }
        if (Shape.Size.Y < 0.0f)
        {
            Swap(Part.UvMin.Y, Part.UvMax.Y);
        }
        Low = FVector2(FMath::Min(Low.X, Part.Min.X), FMath::Min(Low.Y, Part.Min.Y));
        High = FVector2(FMath::Max(High.X, Part.Max.X), FMath::Max(High.Y, Part.Max.Y));
        Parts.Add(Part);
    }
    if (Parts.IsEmpty() || bLoading)
    {
        return bLoading;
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
    return true;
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
