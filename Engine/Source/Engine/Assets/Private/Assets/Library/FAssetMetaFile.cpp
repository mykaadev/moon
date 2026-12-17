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
    // A mesh's import settings, when it has any. A bad value keeps the asset, with the defaults
    if (FName::FromRuntime(Meta.Type) == FAssetsAssetTypes::Mesh && (*Root)["Import"].IsTable())
    {
        TArray<FString> UnknownKeys;
        FMeshImportSettings Import;
        const TResult<void> Read =
            FPropertyText::Read(FReflection::GetStruct<FMeshImportSettings>(), &Import, *Text, "Import", &UnknownKeys);
        if (Read.IsError())
        {
            AddWarning(OutWarnings,
                FString::Format("'{}': {}. The mesh uses the default import settings.", MetaPath, Read.GetError().Message));
        }
        else
        {
            Meta.Import = Import;
        }
        for (const FString& Key : UnknownKeys)
        {
            AddWarning(OutWarnings,
                FString::Format("'{}': [Import] has no setting named '{}'. It is ignored and dropped on the next save.",
                    MetaPath, Key));
        }
    }
    return Meta;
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
    if (FName::FromRuntime(Meta.Type) == FAssetsAssetTypes::Mesh)
    {
        const FString Import = FPropertyText::Write(FReflection::GetStruct<FMeshImportSettings>(), &Meta.Import);
        if (!Import.IsEmpty())
        {
            Text += FTomlWriter::Table("Import");
            Text += Import;
        }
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
