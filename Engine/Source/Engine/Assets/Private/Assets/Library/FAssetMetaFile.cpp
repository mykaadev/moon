#include "Assets/Library/FAssetMetaFile.h"

#include "Assets/Library/FAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

TResult<FAssetMeta> FAssetMetaFile::Load(FStringView MetaPath)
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
    const TOptional<EAssetType> Type = FAssetTypes::FromName(*TypeName);
    if (!Type.IsSet())
    {
        return MakeError("'{}': the Type '{}' is not an asset type. Use Texture, Font or Data.", MetaPath, *TypeName);
    }
    FAssetMeta Meta{.Id = Id.GetValue(), .Type = Type.GetValue()};
    // A mesh's import settings, when it has any
    if (Meta.Type == EAssetType::Mesh && (*Root)["Import"].IsTable())
    {
        const TResult<void> Read =
            FPropertyText::Read(FReflection::GetStruct<FMeshImportSettings>(), &Meta.Import, *Text, "Import");
        if (Read.IsError())
        {
            return MakeError("'{}': {}", MetaPath, Read.GetError().Message);
        }
    }
    return Meta;
}

TResult<void> FAssetMetaFile::Save(const FAssetMeta& Meta, FStringView MetaPath)
{
    FString Text = FTomlWriter::Table("Asset", true);
    Text += FTomlWriter::Line("Id", FTomlWriter::String(Meta.Id.ToString()));
    Text += FTomlWriter::Line("Type", FTomlWriter::String(FAssetTypes::GetName(Meta.Type)));
    const FString Import = FPropertyText::Write(FReflection::GetStruct<FMeshImportSettings>(), &Meta.Import);
    if (Meta.Type == EAssetType::Mesh && !Import.IsEmpty())
    {
        Text += FTomlWriter::Table("Import");
        Text += Import;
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
