#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FAssetTypes.h"
#include "Toml/Library/FTomlWriter.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <toml.hpp>

#include <optional>
#include <string>

TResult<FAssetMeta> FAssetMetaFile::Load(FStringView MetaPath)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(MetaPath);
    if (Text.IsError())
    {
        return Text.GetError();
    }

    const toml::parse_result Parsed = toml::parse(Text.GetValue().ToStdString(), FString(MetaPath).ToStdString());
    if (!Parsed)
    {
        return MakeError("{}:{}: {}.", MetaPath, Parsed.error().source().begin.line, Parsed.error().description());
    }

    const toml::node_view<const toml::node> Asset = Parsed.table()["Asset"];
    const std::optional<std::string> IdText = Asset["Id"].value<std::string>();
    const std::optional<std::string> TypeName = Asset["Type"].value<std::string>();
    if (!IdText.has_value() || !TypeName.has_value())
    {
        return MakeError("'{}' needs an [Asset] section with an Id and a Type.", MetaPath);
    }

    const TOptional<FAssetId> Id = FAssetId::Parse(FStringView(IdText->c_str()));
    if (!Id.IsSet() || !Id->IsValid())
    {
        return MakeError("'{}': the Id '{}' is not a valid GUID.", MetaPath, *IdText);
    }

    const TOptional<EAssetType> Type = FAssetTypes::FromName(FStringView(TypeName->c_str()));
    if (!Type.IsSet())
    {
        return MakeError("'{}': the Type '{}' is not an asset type. Use Texture, Font or Data.", MetaPath, *TypeName);
    }

    FAssetMeta Meta;
    Meta.Id = Id.GetValue();
    Meta.Type = Type.GetValue();
    return Meta;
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
