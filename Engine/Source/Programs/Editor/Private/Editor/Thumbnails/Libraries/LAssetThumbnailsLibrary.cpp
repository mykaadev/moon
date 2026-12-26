#include "Editor/Thumbnails/Libraries/LAssetThumbnailsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Types/FileSystemTypes.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FScenePlane.h"
#include "World/Types/FWorldAssetTypes.h"

/** How many bars the waveform of a sound has */
static constexpr int32 WaveformBars = 40;

FAssetThumbnailView LAssetThumbnailsLibrary::Describe(MEditor& Editor, const FAssetEntry& Entry)
{
    // The type's look: its icon in its color on a dark tint, then the asset's own picture
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(Entry.Type);
    const FColor Color = Type != nullptr ? LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue) : LUILibrary::GetStyle().Colors.EntityOther;
    FAssetThumbnailView View;
    View.Color = Color;
    View.Background = FColor::Lerp(LUILibrary::GetStyle().Colors.PanelHeader, Color, 0.16f);
    View.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    if (Entry.Type == FAssetsAssetTypes::Texture)
    {
        if (const TSharedPtr<ATextureAsset> Picture = RequestPicture(Editor, Entry.Id); Picture.IsValid())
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
        if (const FMaterial* const Material = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().FindMaterialValues(Entry.Id))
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
    else if (const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditorRegistry>().FindDesc(Entry.Type); Desc != nullptr && Desc->Describe.IsSet())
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

TSharedPtr<ATextureAsset> LAssetThumbnailsLibrary::RequestPicture(MEditor& Editor, FAssetId Id)
{
    if (!Id.IsValid())
    {
        return nullptr;
    }
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    Assets.RequestTexture(Id);
    return Assets.FindTexture(Id);
}

TSharedPtr<ATextureAsset> LAssetThumbnailsLibrary::FindPicture(MEditor& Editor, FAssetId Id)
{
    FAssetThumbnailData& Data = GetData(Editor);
    if (const TSharedPtr<ATextureAsset>* const Found = Data.Pictures.Find(Id))
    {
        return *Found;
    }
    TResult<TSharedPtr<ATextureAsset>> Loaded = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().LoadTexture(Id);
    return Data.Pictures.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<ATextureAsset>());
}

TSharedPtr<ASoundAsset> LAssetThumbnailsLibrary::FindSound(MEditor& Editor, FAssetId Id)
{
    FAssetThumbnailData& Data = GetData(Editor);
    if (const TSharedPtr<ASoundAsset>* const Found = Data.Sounds.Find(Id); Found != nullptr && !Found->IsValid())
    {
        return nullptr;
    }

    // One that is held costs nothing to load again, and fails once a worker found it damaged
    TResult<TSharedPtr<ASoundAsset>> Loaded = Editor.GetApplication().GetSubsystem<SAudioSubsystem>().LoadSound(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Id);
    return Data.Sounds.Add(Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<ASoundAsset>());
}

TArray<float> LAssetThumbnailsLibrary::FindWaveform(MEditor& Editor, const FAssetEntry& Entry)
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
        if (const TResult<TUniquePtr<ASoundAsset>> Sound = ASoundAsset::Load(File); Sound.IsOk())
        {
            *Bars = Sound.GetValue()->GetPeaks(WaveformBars);
        }
    });
    Data.Waveforms.Add(Entry.Id, MoveTemp(Waveform));
    return {};
}

bool LAssetThumbnailsLibrary::IsLoading(const MEditor& Editor)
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

void LAssetThumbnailsLibrary::ForgetChanged(MEditor& Editor)
{
    FAssetThumbnailData& Data = GetData(Editor);
    for (const FAssetId Id : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetChangedAssets())
    {
        Data.Sounds.Remove(Id);
        Data.Waveforms.Remove(Id);

        // A texture that loaded takes the new picture by itself
        if (const TSharedPtr<ATextureAsset>* const Found = Data.Pictures.Find(Id); Found != nullptr && !Found->IsValid())
        {
            Data.Pictures.Remove(Id);
        }
    }
}

void LAssetThumbnailsLibrary::ShowFlipbook(MEditor& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    const FFlipbook* const Flipbook = Editor.GetApplication().GetSubsystem<SFlipbookLibrarySubsystem>().FindFlipbook(Entry.Id);
    const TSharedPtr<ATextureAsset> Sheet = Flipbook != nullptr ? RequestPicture(Editor, Flipbook->Texture) : TSharedPtr<ATextureAsset>();
    if (!Sheet.IsValid())
    {
        return;
    }
    const int32 Frame = LFlipbooksLibrary::GetFrameAt(*Flipbook, static_cast<float>(Editor.GetApplication().GetRunSeconds()));
    const FSpritePiece* const Piece = Frame != IndexNone
        ? Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindPiece(Flipbook->Texture, Flipbook->Frames[Frame].Piece)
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

bool LAssetThumbnailsLibrary::ShowPrefab(MEditor& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    SPrefabLibrarySubsystem& Prefabs = Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>();
    if (MWorld* const World = Prefabs.GetWorld(Entry.Id))
    {
        World->RefreshTransforms();
    }

    // Each shown sprite's box on the plane; a prefab with all sprites hidden is shown anyway
    FVector2 Low = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    FVector2 High = FVector2(-LMathLibrary::MaxFloat, -LMathLibrary::MaxFloat);
    TArray<FAssetPicturePart> Parts;
    bool bLoading = false;
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    const TArray<FString> Paths = Prefabs.GetPaths(Entry.Id);
    const bool bAnyShown = Paths.ContainsByPredicate([&Prefabs, &Entry](const FString& Path)
    {
        const FEntity Member = Prefabs.FindPath(Entry.Id, Path);
        return Member.IsValid() && Member.HasComponent<CSpriteComponent>() && Member.GetComponent<CSpriteComponent>().bVisible;
    });
    for (const FString& Path : Paths)
    {
        const FEntity Member = Prefabs.FindPath(Entry.Id, Path);
        const CSpriteComponent* const Sprite = Member.IsValid() ? Member.FindComponent<CSpriteComponent>() : nullptr;
        const CTransformComponent* const Transform = Member.IsValid() ? Member.FindComponent<CTransformComponent>() : nullptr;
        if (Sprite == nullptr || (!Sprite->bVisible && bAnyShown) || Transform == nullptr || !Sprite->Texture.IsValid())
        {
            continue;
        }
        bLoading = Assets.RequestTexture(Sprite->Texture) || bLoading;
        const TSharedPtr<ATextureAsset> Picture = Assets.FindTexture(Sprite->Texture);
        if (!Picture.IsValid())
        {
            continue;
        }
        const FSpriteShape Shape = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindShape(*Sprite, Transform->World.Scale);
        const FSpritePiece* const Piece = Shape.Piece;
        const FVector2 Center = FScenePlane::Of(*Member.GetWorld()).ToPlane(Transform->World.Location) + FVector2(Shape.Middle.X, -Shape.Middle.Y);
        const FVector2 Half = FVector2(LMathLibrary::Abs(Shape.Size.X) * 0.5f, LMathLibrary::Abs(Shape.Size.Y) * 0.5f);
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
        Low = FVector2(LMathLibrary::Min(Low.X, Part.Min.X), LMathLibrary::Min(Low.Y, Part.Min.Y));
        High = FVector2(LMathLibrary::Max(High.X, Part.Max.X), LMathLibrary::Max(High.Y, Part.Max.Y));
        Parts.Add(Part);
    }
    if (Parts.IsEmpty() || bLoading)
    {
        return bLoading;
    }

    // From the plane to the picture's box, from 0 to 1, keeping the prefab's shape
    const float Span = LMathLibrary::Max(LMathLibrary::Max(High.X - Low.X, High.Y - Low.Y), 1.0f);
    const FVector2 Offset = FVector2((Span - (High.X - Low.X)) * 0.5f, (Span - (High.Y - Low.Y)) * 0.5f);
    for (FAssetPicturePart& Part : Parts)
    {
        Part.Min = (Part.Min - Low + Offset) * (1.0f / Span);
        Part.Max = (Part.Max - Low + Offset) * (1.0f / Span);
    }
    View.Parts = MoveTemp(Parts);
    return true;
}

void LAssetThumbnailsLibrary::ShowDrawn(MEditor& Editor, const FAssetEntry& Entry, bool bPrefab, FAssetThumbnailView& View)
{
    if (const ATextureAsset* const Picture = Editor.GetTool<MAssetThumbnailsTool>().FindDrawn(Entry.Id, bPrefab, View.Background))
    {
        View.PictureId = Picture->GetUITextureId();
        View.PictureSize = Picture->GetSize();
        View.bPictureOnTint = true;
    }
}

FAssetThumbnailData& LAssetThumbnailsLibrary::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MAssetThumbnailsTool>().Data;
}
