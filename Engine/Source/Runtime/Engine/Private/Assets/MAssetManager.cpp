#include "Assets/MAssetManager.h"

#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "FileSystem/MFileWatcher.h"
#include "Jobs/MJobSystem.h"
#include "Rendering/Data/FImage.h"
#include "Rendering/Library/FImageFile.h"

// What a texture's decoding job hands back: the image, or why it failed
struct FTextureDecode final
{
    /** The decoded image, once the job succeeded */
    TOptional<FImage> Image;

    /** Why it failed, when it did */
    FString Error;
};
#include "Input/Library/FInputActionFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "Input/Data/FInputActionSet.h"

#include "Assets/MAssetRegistry.h"
#include "Audio/MSound.h"
#include "Rendering/MFont.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"

static constexpr FLogCategory LogAssetManager{"Assets"};

TResult<TUniquePtr<MAssetManager>> MAssetManager::Create(FStringView ContentDirectory, MRenderer& InRenderer, MJobSystem& InJobs)
{
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory);
    if (Registry.IsError())
    {
        return Registry.GetError();
    }
    FLog::Info(LogAssetManager, "Found {} asset(s) in '{}'.", Registry.GetValue()->Num(), ContentDirectory);
    return TUniquePtr<MAssetManager>(new MAssetManager(Registry.StealValue(), InRenderer, InJobs));
}

MAssetManager::MAssetManager(TUniquePtr<MAssetRegistry> InRegistry, MRenderer& InRenderer, MJobSystem& InJobs)
    : Renderer(InRenderer), Jobs(InJobs), Registry(MoveTemp(InRegistry))
{
#if !ENGINE_BUILD_SHIPPING
    // Files changed by other programs, such as an image editor, reload while the program runs; a program without content has none to watch
    if (!FFileSystem::IsDirectory(Registry->GetContentDirectory()))
    {
        return;
    }
    if (TResult<TUniquePtr<MFileWatcher>> Created = MFileWatcher::Create(Registry->GetContentDirectory()); Created.IsOk())
    {
        Watcher = Created.StealValue();
    }
    else
    {
        FLog::Warning(LogAssetManager, "Changed content files will not reload: {}", Created.GetError().Message);
    }
#endif
}

MAssetManager::~MAssetManager()
{
    // A decode still running writes into its own shared result, so it may finish after the manager
    for (const FPendingTexture& Pending : PendingTextures)
    {
        Jobs.Wait(Pending.Job);
    }
}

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

void MAssetManager::RequestTexture(FAssetId Id)
{
    if (FindTexture(Id).IsValid() || FailedTextures.Contains(Id))
    {
        return;
    }
    for (const FPendingTexture& Pending : PendingTextures)
    {
        if (Pending.Id == Id)
        {
            return;
        }
    }
    const TResult<FString> SourcePath = FindSourcePath(Id, EAssetType::Texture);
    if (SourcePath.IsError())
    {
        FLog::Error(LogAssetManager, "A texture cannot be loaded: {}", SourcePath.GetError().Message);
        FailedTextures.Add(Id);
        return;
    }

    StartDecode(Id, SourcePath.GetValue(), false);
}

void MAssetManager::StartDecode(FAssetId Id, FStringView Path, bool bReload)
{
    // The worker only reads the file and decodes it; the texture is made on the main thread
    TSharedPtr<FTextureDecode> Result = MakeShared<FTextureDecode>();
    const FString File(Path);
    const FJobHandle Job = Jobs.Start(1, 1, [Result, File](int32, int32, int32)
    {
        TResult<FImage> Image = FImageFile::LoadPng(File);
        if (Image.IsError())
        {
            Result->Error = Image.GetError().Message;
            return;
        }
        Result->Image = Image.StealValue();
    });
    PendingTextures.Add({.Id = Id, .Job = Job, .Result = Result, .bReload = bReload});
}

TSharedPtr<MTexture> MAssetManager::FindTexture(FAssetId Id) const
{
    if (const TSharedPtr<MTexture>* const Requested = RequestedTextures.Find(Id))
    {
        return *Requested;
    }
    if (const TWeakPtr<MTexture>* const Cached = Textures.Find(Id))
    {
        return Cached->Pin();
    }
    return {};
}

void MAssetManager::Update()
{
    ChangedFiles.SetNum(0);
    if (Watcher.IsValid())
    {
        ChangedFiles = Watcher->Poll();
        if (!ChangedFiles.IsEmpty())
        {
            ApplyChanges();
        }
    }
    for (int32 Index = PendingTextures.Num() - 1; Index >= 0; --Index)
    {
        const FPendingTexture& Pending = PendingTextures[Index];
        if (!MJobSystem::IsDone(Pending.Job))
        {
            continue;
        }
        if (Pending.Result->Image.IsSet())
        {
            const FString Name = FString::Format("{}", Pending.Id);
            TResult<TUniquePtr<MTexture>> Created = Renderer.CreateTexture(Pending.Result->Image.GetValue(), Name);
            const TSharedPtr<MTexture> Loaded = Pending.bReload ? FindTexture(Pending.Id) : TSharedPtr<MTexture>();
            if (Created.IsOk() && Loaded.IsValid())
            {
                // The loaded texture takes the new image; the old one goes with the new object
                Loaded->SwapImage(*Created.GetValue());
                FLog::Info(LogAssetManager, "Reloaded the texture {}.", Pending.Id);
            }
            else if (Created.IsOk())
            {
                TSharedPtr<MTexture> Texture(Created.StealValue());
                Textures.Add(Pending.Id, TWeakPtr<MTexture>(Texture));
                RequestedTextures.Add(Pending.Id, Texture);
            }
            else
            {
                FLog::Error(LogAssetManager, "A texture cannot be loaded: {}", Created.GetError().Message);
                FailedTextures.Add(Pending.Id);
            }
        }
        else
        {
            FLog::Error(LogAssetManager, "A texture cannot be loaded: {}", Pending.Result->Error);
            FailedTextures.Add(Pending.Id);
        }
        PendingTextures.RemoveAt(Index);
    }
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

void MAssetManager::ApplyChanges()
{
    // New, moved or removed files, and changed .meta files, change the index
    bool bRescan = false;
    for (const FFileChange& Change : ChangedFiles)
    {
        bRescan = bRescan || Change.Change != EFileChange::Modified || Change.Path.EndsWith(".meta");
    }
    if (bRescan)
    {
        if (const TResult<void> Scanned = Registry->Rescan(); Scanned.IsError())
        {
            FLog::Warning(LogAssetManager, "{}", Scanned.GetError().Message);
        }
    }

    // A changed texture reloads where it is used; sounds and fonts load fresh the next time
    const TArray<FAssetEntry> Entries = Registry->GetEntries();
    for (const FFileChange& Change : ChangedFiles)
    {
        if (Change.Change != EFileChange::Modified)
        {
            continue;
        }
        for (const FAssetEntry& Entry : Entries)
        {
            if (FPath::Normalize(Entry.SourcePath) != Change.Path)
            {
                continue;
            }
            switch (Entry.Type)
            {
            case EAssetType::Texture:
                FailedTextures.Remove(Entry.Id);
                if (FindTexture(Entry.Id).IsValid())
                {
                    StartDecode(Entry.Id, Change.Path, true);
                }
                break;
            case EAssetType::Sound:
                Sounds.Remove(Entry.Id);
                break;
            case EAssetType::Flipbook:
                Flipbooks.Remove(Entry.Id);
                break;
            case EAssetType::Font:
            {
                TArray<FFontKey> Sizes;
                for (const auto& [Key, Font] : Fonts)
                {
                    if (Key.Id == Entry.Id)
                    {
                        Sizes.Add(Key);
                    }
                }
                for (const FFontKey& Key : Sizes)
                {
                    Fonts.Remove(Key);
                }
                break;
            }
            default:
                break;
            }
        }
    }
}

TResult<void> MAssetManager::RescanContent()
{
    return Registry->Rescan();
}

const FFlipbook* MAssetManager::FindFlipbook(FAssetId Id)
{
    if (const TOptional<FFlipbook>* const Read = Flipbooks.Find(Id))
    {
        return Read->IsSet() ? &Read->GetValue() : nullptr;
    }
    const TResult<FString> Text = LoadText(Id, EAssetType::Flipbook);
    TResult<FFlipbook> Parsed = Text.IsOk() ? FFlipbooks::Parse(Text.GetValue(), FString::Format("{}", Id)) : TResult<FFlipbook>(Text.GetError());
    if (Parsed.IsError())
    {
        FLog::Error(LogAssetManager, "A flipbook cannot be read: {}", Parsed.GetError().Message);
        Flipbooks.Add(Id, TOptional<FFlipbook>());
        return nullptr;
    }
    const TOptional<FFlipbook>& Kept = Flipbooks.Add(Id, Parsed.StealValue());
    return &Kept.GetValue();
}

TResult<FString> MAssetManager::LoadText(FAssetId Id, EAssetType Expected) const
{
    const TResult<FString> Path = FindSourcePath(Id, Expected);
    if (Path.IsError())
    {
        return Path.GetError();
    }
    return FFileSystem::ReadTextFile(Path.GetValue());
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
