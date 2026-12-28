#include "Authoring/Packing/Libraries/LGamePacksLibrary.h"

#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Packing/Libraries/LChunkPlanLibrary.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Packing/Libraries/LPackWriterLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "World/Chunks/Libraries/LChunksLibrary.h"
#include "World/Chunks/Types/FChunk.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

// The type of the assets that say what is in a chunk
static constexpr FName ChunkType = FName("Chunk");

static constexpr FLogCategory LogPacking = FLogCategory("Packing");

static constexpr double BytesPerMegabyte = 1024.0 * 1024.0;

void LGamePacksLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    FCommandDesc List("chunk.list", "List Chunks");
    List.Category = "Asset";
    List.Description = "Lists the chunks of the game, or with a name the assets in one and why each is there. Base is the rest of the game.";
    List.Inputs = {FCommandInput::MakeOptional("chunk", "chunk", "The name of a chunk, or Base")};
    List.bReadsOnly = true;
    List.bAnswersList = true;
    List.Run = MCommandRegistry::Bind(&LGamePacksLibrary::List, Context);
    Commands.Register(MoveTemp(List));

    FCommandDesc Desc("game.pack", "Pack a Game to Share");
    Desc.Category = "Asset";
    Desc.Description = "Puts the content of a game to share into packed files, one for each Chunk. Zip Project does this itself.";
    Desc.Inputs = {FCommandInput::MakeRequired("folder", "folder of the game to share", "The folder with the program, as Zip Project makes it")};
    Desc.Run = MCommandRegistry::Bind(&LGamePacksLibrary::Pack, Context);
    Commands.Register(MoveTemp(Desc));
}

TResult<FPackKey> LGamePacksLibrary::FindKey(FStringView ProjectDirectory)
{
    const FString Path = LPathLibrary::Combine(ProjectDirectory, KeyFile);
    if (LFileSystemLibrary::IsFile(Path))
    {
        const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Path);
        ENGINE_RETURN_IF_ERROR(Text);
        const TOptional<FPackKey> Key = FPackKey::FromText(Text.GetValue());
        if (!Key.IsSet())
        {
            return MakeError("'{}' is not a key: it has 64 letters and digits. Put the right one back, or delete the file for a new key, which only fits games that are packed again.", Path);
        }
        return Key.GetValue();
    }
    const TResult<FPackKey> Key = FPackKey::MakeNew();
    ENGINE_RETURN_IF_ERROR(Key);
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::WriteTextFile(Path, FString::Format("{}\n", Key->ToText())));
    return Key;
}

TArray<FAssetId> LGamePacksLibrary::FindIds(TArrayView<const uint8> Bytes)
{
    // An id is 36 letters with a dash at four places, wherever it is
    static constexpr int32 Length = 36;
    TArray<FAssetId> Ids;
    const char* const Text = reinterpret_cast<const char*>(Bytes.GetData());
    for (int32 At = 8; At + Length - 8 <= Bytes.Num(); ++At)
    {
        if (Text[At] == '-' && Text[At + 5] == '-' && Text[At + 10] == '-' && Text[At + 15] == '-')
        {
            if (const TOptional<FAssetId> Id = FAssetId::Parse(FStringView(Text + At - 8, Length)); Id.IsSet())
            {
                Ids.AddUnique(Id.GetValue());
            }
        }
    }
    return Ids;
}

TResult<TArray<FGameChunk>> LGamePacksLibrary::FindChunks(const FAuthoringCommandContext& Context, const TSet<FAssetId>& Shipped)
{
    const MAssetRegistry& Assets = *Context.Assets;
    TArray<FGameChunk> Chunks;
    FGameChunk& Base = Chunks.Emplace();
    Base.Name = FString(LChunksLibrary::BaseName);
    TArray<FAssetEntry> Entries;
    TMap<FAssetId, int32> Places;
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        if (Entry.Module.IsEmpty() && Shipped.Contains(Entry.Id))
        {
            Places.Add(Entry.Id, Entries.Num());
            Entries.Add(Entry);
        }
    }
    TArray<FChunkNode> Nodes;
    Nodes.SetNum(Entries.Num());

    // What each chunk takes by name and by folder
    for (const FAssetEntry& Entry : Assets.GetEntries(ChunkType))
    {
        const TResult<FString> Text = Assets.LoadText(Entry.Id, ChunkType);
        ENGINE_RETURN_IF_ERROR(Text);
        FChunk Chunk;
        ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(LReflectionLibrary::GetStruct<FChunk>(), &Chunk, Text.GetValue(), Assets.GetDisplayPath(Entry)));
        const int32 Number = Chunks.Num();
        FGameChunk Made;
        Made.Name = MAssetRegistry::GetDisplayName(Entry);
        Made.bEncrypted = Chunk.bEncrypted;
        if (Chunks.ContainsByPredicate([&Made](const FGameChunk& Each) { return Each.Name.View().Equals(Made.Name, ECaseSensitivity::Insensitive); }))
        {
            return MakeError("Two chunks are called '{}'. Rename one, as each gets a file of its name. '{}' is the rest of the game.", Made.Name, LChunksLibrary::BaseName);
        }
        const auto Take = [&](int32 Place) -> TResult<void>
        {
            if (Nodes[Place].Chunk != IndexNone && Nodes[Place].Chunk != Number)
            {
                return MakeError("The chunks '{}' and '{}' both take {}. Take it out of one.", Chunks[Nodes[Place].Chunk].Name, Made.Name, Assets.GetDisplayPath(Entries[Place]));
            }
            Made.Taken += Nodes[Place].Chunk == IndexNone ? 1 : 0;
            Nodes[Place].Chunk = Number;
            return {};
        };
        for (const FAssetId Id : Chunk.Assets)
        {
            if (const int32* const Place = Places.Find(Id))
            {
                ENGINE_RETURN_IF_ERROR(Take(*Place));
            }
        }
        for (const FString& Folder : Chunk.Folders)
        {
            const FString Inside = LPathLibrary::Combine(Assets.GetContentDirectory(), Folder);
            for (int32 Place = 0; Place < Entries.Num(); ++Place)
            {
                if (LPathLibrary::IsInside(Entries[Place].File, Inside))
                {
                    ENGINE_RETURN_IF_ERROR(Take(Place));
                }
            }
        }
        if (Made.Taken == 0)
        {
            return MakeError("The chunk '{}' takes nothing that is in the game. Add a scene or a folder to it, or delete it.", Made.Name);
        }
        Chunks.Add(MoveTemp(Made));
    }

    // What uses what: each id in the file of an asset, and in the entities of a scene or a prefab
    const FString ProjectDirectory = LPathLibrary::GetDirectory(Context.ProjectFile);
    FString Named;
    if (const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Context.ProjectFile); Text.IsOk())
    {
        Named = Text.GetValue();
    }
    const FString SourceFolder = LPathLibrary::Combine(ProjectDirectory, "Source");
    if (Chunks.Num() > 1 && LFileSystemLibrary::IsDirectory(SourceFolder))
    {
        const TResult<TArray<FString>> Sources = LFileSystemLibrary::ListFiles(SourceFolder, true);
        ENGINE_RETURN_IF_ERROR(Sources);
        for (const FString& Source : *Sources)
        {
            const FString Extension = LPathLibrary::GetExtension(Source);
            if (Extension == "cpp" || Extension == "h")
            {
                const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Source);
                ENGINE_RETURN_IF_ERROR(Text);
                Named += Text.GetValue();
            }
        }
    }
    for (int32 Place = 0; Chunks.Num() > 1 && Place < Entries.Num(); ++Place)
    {
        const FAssetEntry& Entry = Entries[Place];
        TArray<FString> Files;
        Files.Add(Entry.File);
        if (const FString Own = LPathLibrary::Combine(Assets.GetContentDirectory(), Entry.Id.ToString()); LFileSystemLibrary::IsDirectory(Own))
        {
            const TResult<TArray<FString>> Objects = LFileSystemLibrary::ListFiles(Own, true);
            ENGINE_RETURN_IF_ERROR(Objects);
            Files.Append(Objects.GetValue());
        }
        for (const FString& File : Files)
        {
            const TResult<TArray<uint8>> Bytes = LFileSystemLibrary::ReadBinaryFile(File);
            ENGINE_RETURN_IF_ERROR(Bytes);
            for (const FAssetId Id : FindIds(Bytes.GetValue()))
            {
                if (const int32* const Used = Places.Find(Id); Used != nullptr && *Used != Place)
                {
                    Nodes[Place].Uses.AddUnique(*Used);
                }
            }
        }
        Nodes[Place].bAlways = Named.Contains(Entry.Id.ToString(), ECaseSensitivity::Insensitive) || Named.Contains(MAssetRegistry::GetDisplayName(Entry), ECaseSensitivity::Insensitive);
    }
    const TArray<int32> Owners = LChunkPlanLibrary::Make(Nodes);
    TArray<int32> Users;
    Users.SetNum(Entries.Num(), IndexNone);
    for (int32 Place = 0; Place < Entries.Num(); ++Place)
    {
        for (const int32 Used : Nodes[Place].Uses)
        {
            // One of another chunk or of the base game says more than one of the same
            Users[Used] = Users[Used] == IndexNone || Owners[Users[Used]] == Owners[Used] ? Place : Users[Used];
        }
    }
    for (int32 Place = 0; Place < Entries.Num(); ++Place)
    {
        FGameChunk& Chunk = Chunks[LMathLibrary::Max(Owners[Place], 0)];
        Chunk.Assets.Add(Entries[Place].Id);
        const FString User = Users[Place] != IndexNone ? Assets.GetDisplayPath(Entries[Users[Place]]) : FString();
        Chunk.Reasons.Add(Nodes[Place].Chunk != IndexNone ? FString("The chunk names it, or its folder")
            : Nodes[Place].bAlways               ? FString("The project file or the code names it")
            : User.IsEmpty()                     ? FString("No other asset uses it")
                                                 : FString::Format("{} uses it", User));
        for (const int32 Used : Nodes[Place].Uses)
        {
            // The game can be there without the chunk, and then this is missing
            if (Owners[Used] != IndexNone && Owners[Used] != Owners[Place])
            {
                LLogLibrary::Warning(LogPacking, "{} uses {}, which is in the chunk '{}'. Without it, it is missing. Check with LChunksLibrary::Has before you open it.",
                    Assets.GetDisplayPath(Entries[Place]), Assets.GetDisplayPath(Entries[Used]), Chunks[Owners[Used]].Name);
            }
        }
    }
    return Chunks;
}

TResult<FCommandResult> LGamePacksLibrary::Pack(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there is no game to pack.");
    }
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(Context.ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    const FString Folder = LPathLibrary::Normalize(LPathLibrary::MakeAbsolute(Arguments.GetArgumentOr("folder", "")));

    if (!LFileSystemLibrary::IsDirectory(LPathLibrary::Combine(Folder, "Content")))
    {
        return MakeError("'{}' is not a game to share: it has no folder Content.", Folder);
    }

    // Each asset by its file in the game to share: its own, that of its entities, and what was made of a mesh
    TMap<FString, FAssetId> Files;
    TSet<FAssetId> Shipped;
    const FString Cooked = LPathLibrary::Combine(Folder, "Intermediate/Cooked");
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Module.IsEmpty())
        {
            const FString File = LPathLibrary::Combine(LPathLibrary::Combine(Folder, "Content"), Context.Assets->GetContentPath(Entry));
            if (!LFileSystemLibrary::IsFile(File))
            {
                continue;
            }
            Shipped.Add(Entry.Id);
            Files.Add(LPathLibrary::Normalize(File).ToLower(), Entry.Id);
        }
        if (Entry.Type == FAssetsAssetTypes::Mesh && LCookedFileLibrary::CanCook(Entry.File))
        {
            const TResult<uint64> Key = LCookedFileLibrary::ReadKey(Entry.File);
            ENGINE_RETURN_IF_ERROR(Key);
            for (const FStringView Extension : {FStringView("mesh"), FStringView("images")})
            {
                Files.Add(LPathLibrary::Normalize(LCookedFileLibrary::GetPath(Cooked, Key.GetValue(), Extension)).ToLower(), Entry.Id);
            }
        }
    }
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        // One that could not be made is told by asset.cook
        const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindDesc(Entry.Type);
        const TResult<FString> File = Type != nullptr && Type->GetCookedFile ? Type->GetCookedFile(*Context.Assets, Entry, Cooked) : TResult<FString>(FString());
        if (File.IsOk() && !File->IsEmpty())
        {
            Files.Add(LPathLibrary::Normalize(*File).ToLower(), Entry.Id);
        }
    }
    TResult<TArray<FGameChunk>> Chunks = FindChunks(Context, Shipped);
    ENGINE_RETURN_IF_ERROR(Chunks);
    Chunks.GetValue()[0].bEncrypted = Project->bEncrypted;
    TMap<FAssetId, int32> Owners;
    for (int32 Index = 0; Index < Chunks->Num(); ++Index)
    {
        for (const FAssetId Id : Chunks.GetValue()[Index].Assets)
        {
            Owners.Add(Id, Index);
        }
    }

    TArray<TArray<FPackInput>> Inputs;
    Inputs.SetNum(Chunks->Num());
    for (const FStringView Part : {FStringView("Content"), FStringView("Config"), FStringView("Modules"), FStringView("Intermediate/Cooked")})
    {
        const FString Directory = LPathLibrary::Combine(Folder, Part);
        if (!LFileSystemLibrary::IsDirectory(Directory))
        {
            continue;
        }
        const TResult<TArray<FString>> Found = LFileSystemLibrary::ListFiles(Directory, true);
        ENGINE_RETURN_IF_ERROR(Found);
        for (const FString& File : *Found)
        {
            const FString Whole = LPathLibrary::Normalize(File);
            FPackInput Input;
            Input.Source = File;
            Input.Path = FString(Whole.View().RightChop(Folder.Len() + 1));

            // The entities of a scene are in Content/<its id>
            const FAssetId* Asset = Files.Find(Whole.ToLower());
            if (Asset == nullptr && LPathLibrary::IsInside(Whole, Cooked))
            {
                // It was made of an asset that is not in the game, or of an older file of one
                continue;
            }
            const TArray<FString> Names = Input.Path.Split("/", true);
            const TOptional<FAssetId> Owner = Asset == nullptr && Names.Num() > 2 && Names[0] == "Content" ? FAssetId::Parse(Names[1]) : TOptional<FAssetId>();
            Asset = Owner.IsSet() ? &Owner.GetValue() : Asset;
            const int32* const Chunk = Asset != nullptr ? Owners.Find(*Asset) : nullptr;
            Inputs[Chunk != nullptr ? *Chunk : 0].Add(MoveTemp(Input));
        }
    }
    const bool bSecret = Chunks->ContainsByPredicate([](const FGameChunk& Each) { return Each.bEncrypted; });
    TOptional<FPackKey> Key;
    if (bSecret)
    {
        const TResult<FPackKey> Found = FindKey(LPathLibrary::GetDirectory(Context.ProjectFile));
        ENGINE_RETURN_IF_ERROR(Found);
        Key = Found.GetValue();
    }
    MJobSystem Jobs(MJobSystem::GetDefaultWorkerCount());
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Chunk", "Files", "Size", "Packed", "Encrypted"};
    for (int32 Index = 0; Index < Chunks->Num(); ++Index)
    {
        const FGameChunk& Chunk = Chunks.GetValue()[Index];
        const FString Path = LPathLibrary::Combine(LPathLibrary::Combine(Folder, LChunksLibrary::PacksFolder), FString::Format("{}.{}", Chunk.Name, LChunksLibrary::PackExtension));
        const TResult<FPackReport> Report = LPackWriterLibrary::Write(Path, Chunk.Name, MoveTemp(Inputs[Index]), Chunk.bEncrypted ? &Key.GetValue() : nullptr, &Jobs);
        ENGINE_RETURN_IF_ERROR(Report);
        Table.Rows.Add({Chunk.Name, FString::Format("{}", Report->Files), FString::Format("{:.1f} MB", static_cast<double>(Report->Bytes) / BytesPerMegabyte),
            FString::Format("{:.1f} MB", static_cast<double>(Report->PackedBytes) / BytesPerMegabyte), FString(Chunk.bEncrypted ? "yes" : "no")});
    }
    return Result;
}

TResult<FCommandResult> LGamePacksLibrary::List(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there are no chunks.");
    }
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(Context.ProjectFile);
    ENGINE_RETURN_IF_ERROR(Project);
    TSet<FAssetId> Shipped;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type != FWorldAssetTypes::Scene || Project->HasScene(Entry.Id))
        {
            Shipped.Add(Entry.Id);
        }
    }
    const TResult<TArray<FGameChunk>> Chunks = FindChunks(Context, Shipped);
    ENGINE_RETURN_IF_ERROR(Chunks);
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    const FString Name = Arguments.GetArgumentOr("chunk", "");
    if (Name.IsEmpty())
    {
        Table.Columns = {"Chunk", "Assets", "Named", "Encrypted"};
        for (const FGameChunk& Chunk : *Chunks)
        {
            const bool bEncrypted = Chunk.bEncrypted || (Project->bEncrypted && Chunk.Name == LChunksLibrary::BaseName);
            Table.Rows.Add({Chunk.Name, FString::Format("{}", Chunk.Assets.Num()), FString::Format("{}", Chunk.Taken), FString(bEncrypted ? "yes" : "no")});
        }
        return Result;
    }
    const FGameChunk* const Found = Chunks->FindByPredicate([&Name](const FGameChunk& Each) { return Each.Name.View().Equals(Name, ECaseSensitivity::Insensitive); });
    if (Found == nullptr)
    {
        return MakeError("There is no chunk called '{}'.", Name);
    }
    Table.Columns = {"Asset", "Why"};
    for (int32 Index = 0; Index < Found->Assets.Num(); ++Index)
    {
        Table.Rows.Add({Context.Assets->GetDisplayPath(*Context.Assets->FindAsset(Found->Assets[Index])), Found->Reasons[Index]});
    }
    return Result;
}
