#include "Assets/MAssetManager.h"
#include "Input/Library/FInputActionFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "Input/Data/FInputActionSet.h"

#include "Assets/MAssetRegistry.h"
#include "Audio/MSound.h"
#include "Rendering/MFont.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"

static constexpr FLogCategory LogAssetManager{"Assets"};

TResult<TUniquePtr<MAssetManager>> MAssetManager::Create(FStringView ContentDirectory, MRenderer& InRenderer)
{
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory);
    if (Registry.IsError())
    {
        return Registry.GetError();
    }
    FLog::Info(LogAssetManager, "Found {} asset(s) in '{}'.", Registry.GetValue()->Num(), ContentDirectory);
    return TUniquePtr<MAssetManager>(new MAssetManager(Registry.StealValue(), InRenderer));
}

MAssetManager::MAssetManager(TUniquePtr<MAssetRegistry> InRegistry, MRenderer& InRenderer)
    : Renderer(InRenderer), Registry(MoveTemp(InRegistry))
{
}

MAssetManager::~MAssetManager() = default;

TResult<TSharedPtr<MTexture>> MAssetManager::LoadTexture(FAssetId Id)
{
    if (const TWeakPtr<MTexture>* const Cached = Textures.Find(Id))
    {
        if (TSharedPtr<MTexture> Alive = Cached->Pin())
        {
            return Alive;
        }
    }

    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Texture);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }

    TResult<TUniquePtr<MTexture>> Loaded = Renderer.LoadTexture(SourcePath.GetValue());
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MTexture> Texture(Loaded.StealValue());
    Textures.Add(Id, TWeakPtr<MTexture>(Texture));
    return Texture;
}

TResult<TSharedPtr<MSound>> MAssetManager::LoadSound(FAssetId Id)
{
    if (const TWeakPtr<MSound>* const Cached = Sounds.Find(Id))
    {
        if (TSharedPtr<MSound> Alive = Cached->Pin())
        {
            return Alive;
        }
    }
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Sound);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    TResult<TUniquePtr<MSound>> Loaded = MSound::Load(SourcePath.GetValue());
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MSound> Sound(Loaded.StealValue());
    Sounds.Add(Id, TWeakPtr<MSound>(Sound));
    return Sound;
}

TResult<TSharedPtr<MFont>> MAssetManager::LoadFont(FAssetId Id, float PixelHeight)
{
    ENGINE_CHECKF(PixelHeight > 0.0f, "A font needs a positive pixel height.");

    const FFontKey Key{Id, PixelHeight};
    if (const TWeakPtr<MFont>* const Cached = Fonts.Find(Key))
    {
        if (TSharedPtr<MFont> Alive = Cached->Pin())
        {
            return Alive;
        }
    }

    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Font);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }

    TResult<TUniquePtr<MFont>> Loaded = Renderer.LoadFont(SourcePath.GetValue(), PixelHeight);
    if (Loaded.IsError())
    {
        return Loaded.GetError();
    }
    TSharedPtr<MFont> Font(Loaded.StealValue());
    Fonts.Add(Key, TWeakPtr<MFont>(Font));
    return Font;
}

TResult<MDataAsset> MAssetManager::LoadData(FAssetId Id) const
{
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Data);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    return MDataAsset::Load(SourcePath.GetValue());
}

TResult<FInputActionSet> MAssetManager::LoadInputActions(FAssetId Id) const
{
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::InputActions);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(SourcePath.GetValue());
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return FInputActionFile::Parse(Text.GetValue(), SourcePath.GetValue());
}

TResult<void> MAssetManager::RescanContent()
{
    return Registry->Rescan();
}

TResult<FString> MAssetManager::FindSourcePath(FAssetId Id, EAssetType Expected) const
{
    const FAssetEntry* const Entry = Registry->Find(Id);
    if (Entry == nullptr)
    {
        return MakeError("No asset has the id {}. Check the id, and that the asset's .meta file is in '{}'.", Id, Registry->GetContentDirectory());
    }
    if (Entry->Type != Expected)
    {
        return MakeError("The asset {} ('{}') is a {}, not a {}.", Id, Entry->SourcePath, FAssetTypes::GetName(Entry->Type), FAssetTypes::GetName(Expected));
    }
    return Entry->SourcePath;
}
