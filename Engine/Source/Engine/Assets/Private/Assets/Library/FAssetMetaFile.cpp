#include "Assets/Library/FAssetMetaFile.h"

#include "Assets/FAssetsAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

TResult<FAssetMeta> FAssetMetaFile::Load(FStringView MetaPath, TArray<FString>* OutWarnings)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(MetaPath);
    ENGINE_RETURN_IF_ERROR(Text);
    const TResult<FTomlNode> Root = FTomlNode::Parse(*Text, MetaPath);
    ENGINE_RETURN_IF_ERROR(Root);
    const FTomlNode Asset = (*Root)["Asset"];
    const TOptional<FString> IdText = Asset["Id"].GetString();
    const TOptional<FString> TypeName = Asset["Type"].GetString();
    if (!IdText.IsSet() || !TypeName.IsSet())
    {
        return MakeError("'{}' needs an [Asset] section with an Id and a Type.", MetaPath);
    }
    const TOptional<FAssetId> Id = FAssetId::Parse(*IdText);
    if (!Id.IsSet() || !Id->IsValid())
    {
        return MakeError("'{}': the Id '{}' is not a valid GUID.", MetaPath, *IdText);
    }
    FAssetMeta Meta;
    Meta.Id = Id.GetValue();
    Meta.Type = *TypeName;

    // Its import settings, when its type has any. A bad value keeps the asset, with the defaults
    if (const FImportSettings Import = FindImport(Meta); Import.Struct != nullptr && (*Root)["Import"].IsTable())
    {
        TArray<FString> UnknownKeys;
        const TResult<void> Read = FPropertyText::Read(*Import.Struct, Import.Values, *Text, "Import", &UnknownKeys);
        if (Read.IsError())
        {
            Meta.MeshImport = FMeshImportSettings();
            Meta.TextureImport = FTextureImportSettings();
            AddWarning(OutWarnings,
                FString::Format("'{}': {}. It uses the default import settings.", MetaPath, Read.GetError().Message));
        }
        for (const FString& Key : UnknownKeys)
        {
            AddWarning(OutWarnings,
                FString::Format("'{}': [Import] has no setting named '{}'. It is ignored and dropped on the next save.",
                    MetaPath, Key));
        }
    }
    if (FName::FromRuntime(Meta.Type) == FAssetsAssetTypes::Texture && (*Root)["Sprites"].IsTable())
    {
        if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FSpriteSheet>(), &Meta.Sprites, *Text, "Sprites"); Read.IsError())
        {
            Meta.Sprites = FSpriteSheet();
            AddWarning(OutWarnings, FString::Format("'{}': {}. The picture has no pieces.", MetaPath, Read.GetError().Message));
        }
    }
    return Meta;
}

FAssetMeta FAssetMetaFile::LoadOf(FStringView SourcePath)
{
    const FString MetaPath = GetMetaPath(SourcePath);
    TResult<FAssetMeta> Read = FFileSystem::IsFile(MetaPath) ? Load(MetaPath) : TResult<FAssetMeta>(FAssetMeta());
    return Read.IsOk() ? Read.StealValue() : FAssetMeta();
}

FString FAssetMetaFile::FindFile(FStringView Directory, const FAssetId& Id, TArrayView<const FStringView> Extensions)
{
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory, true);
    if (Files.IsError() || !Id.IsValid())
    {
        return FString();
    }
    const FString Wanted = Id.ToString();
    for (const FString& Meta : *Files)
    {
        // Only the meta files of the right kind are read
        const FString Source = IsMetaPath(Meta) ? Meta.LeftChop(FAssetMeta::FileExtension.Len() + 1) : FString();
        const FString Extension = FPath::GetExtension(Source);
        bool bRightKind = false;
        for (const FStringView Each : Extensions)
        {
            bRightKind |= Extension.Equals(Each, ECaseSensitivity::Insensitive);
        }
        if (!bRightKind)
        {
            continue;
        }
        const TResult<FString> Text = FFileSystem::ReadTextFile(Meta);
        if (Text.IsOk() && Text->Contains(Wanted, ECaseSensitivity::Insensitive))
        {
            return Source;
        }
    }
    return FString();
}

FImportSettings FAssetMetaFile::FindImport(FAssetMeta& Meta)
{
    FImportSettings Settings;
    const FName Type = FName::FromRuntime(Meta.Type);
    if (Type == FAssetsAssetTypes::Mesh)
    {
        Settings.Struct = &FReflection::GetStruct<FMeshImportSettings>();
        Settings.Values = &Meta.MeshImport;
    }
    else if (Type == FAssetsAssetTypes::Texture)
    {
        Settings.Struct = &FReflection::GetStruct<FTextureImportSettings>();
        Settings.Values = &Meta.TextureImport;
    }
    return Settings;
}

TResult<FAssetMeta> FAssetMetaFile::Create(FStringView SourcePath, FStringView Type)
{
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = FString(Type);
    ENGINE_RETURN_IF_ERROR(Save(Meta, GetMetaPath(SourcePath)));
    return Meta;
}

TResult<void> FAssetMetaFile::Save(const FAssetMeta& Meta, FStringView MetaPath)
{
    FString Text = FTomlWriter::Table("Asset", true);
    Text += FTomlWriter::Line("Id", FTomlWriter::String(Meta.Id.ToString()));
    Text += FTomlWriter::Line("Type", FTomlWriter::String(Meta.Type));
    FAssetMeta Written = Meta;
    if (const FImportSettings Import = FindImport(Written); Import.Struct != nullptr)
    {
        const FString Changed = FPropertyText::Write(*Import.Struct, Import.Values);
        if (!Changed.IsEmpty())
        {
            Text += FTomlWriter::Table("Import");
            Text += Changed;
        }
    }
    if (const FString Sprites = FPropertyText::Write(FReflection::GetStruct<FSpriteSheet>(), &Meta.Sprites, false, "Sprites"); !Sprites.IsEmpty())
    {
        Text += FTomlWriter::Table("Sprites");
        Text += Sprites;
    }
    return FFileSystem::WriteTextFile(MetaPath, Text);
}

FString FAssetMetaFile::GetMetaPath(FStringView SourcePath)
{
    return FString::Format("{}.{}", SourcePath, FAssetMeta::FileExtension);
}

bool FAssetMetaFile::IsMetaPath(FStringView Path)
{
    return FPath::GetExtension(Path).Equals(FAssetMeta::FileExtension, ECaseSensitivity::Insensitive);
}

void FAssetMetaFile::AddWarning(TArray<FString>* OutWarnings, FString Message)
{
    if (OutWarnings != nullptr)
    {
        OutWarnings->Add(MoveTemp(Message));
    }
}
