#include "Assets/Library/FAssetMetaFile.h"

#include "Assets/Library/FAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

TResult<FAssetMeta> FAssetMetaFile::Load(FStringView MetaPath)
{
    const TResult<FTomlNode> Root = FTomlNode::ReadFile(MetaPath);
    if (Root.IsError())
    {
        return Root.GetError();
    }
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
    return FAssetMeta{.Id = Id.GetValue(), .Type = Type.GetValue()};
}

TResult<void> FAssetMetaFile::Save(const FAssetMeta& Meta, FStringView MetaPath)
{
    FString Text = FTomlWriter::Table("Asset", true);
    Text += FTomlWriter::Line("Id", FTomlWriter::String(Meta.Id.ToString()));
    Text += FTomlWriter::Line("Type", FTomlWriter::String(FAssetTypes::GetName(Meta.Type)));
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
