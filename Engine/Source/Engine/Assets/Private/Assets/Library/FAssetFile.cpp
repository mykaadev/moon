#include "Assets/Library/FAssetFile.h"

#include "Assets/FAssetsAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

TResult<FAssetMeta> FAssetFile::LoadMeta(FStringView Path, TArray<FString>* OutWarnings)
{
    const TResult<FString> Text = FFileSystem::ReadTextFileUntil(Path, DataMark);
    ENGINE_RETURN_IF_ERROR(Text);
    return ParseMeta(*Text, Path, OutWarnings);
}

FAssetMeta FAssetFile::LoadMetaOf(FStringView Path)
{
    TResult<FAssetMeta> Read = FFileSystem::IsFile(Path) ? LoadMeta(Path) : TResult<FAssetMeta>(FAssetMeta());
    return Read.IsOk() ? Read.StealValue() : FAssetMeta();
}

TResult<FAssetMeta> FAssetFile::ParseMeta(FStringView Text, FStringView Path, TArray<FString>* OutWarnings)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, Path);
    ENGINE_RETURN_IF_ERROR(Root);
    const FTomlNode Asset = (*Root)["Asset"];
    const TOptional<FString> IdText = Asset["Id"].GetString();
    const TOptional<FString> TypeName = Asset["Type"].GetString();
    if (!IdText.IsSet() || !TypeName.IsSet())
    {
        return MakeError("'{}' needs an [Asset] section with an Id and a Type.", Path);
    }
    const TOptional<FAssetId> Id = FAssetId::Parse(*IdText);
    if (!Id.IsSet() || !Id->IsValid())
    {
        return MakeError("'{}': the Id '{}' is not a valid GUID.", Path, *IdText);
    }
    FAssetMeta Meta;
    Meta.Id = Id.GetValue();
    Meta.Type = *TypeName;
    Meta.Source = Asset["Source"].GetString().Get(FString());

    // Its import settings, when its type has any. A bad value keeps the asset, with the defaults
    if (const FImportSettings Import = FindImport(Meta); Import.Struct != nullptr && (*Root)["Import"].IsTable())
    {
        TArray<FString> UnknownKeys;
        const TResult<void> Read = FPropertyText::Read(*Import.Struct, Import.Values, (*Root)["Import"], &UnknownKeys);
        if (Read.IsError())
        {
            Meta.MeshImport = FMeshImportSettings();
            Meta.TextureImport = FTextureImportSettings();
            AddWarning(OutWarnings,
                FString::Format("'{}': {}. It uses the default import settings.", Path, Read.GetError().Message));
        }
        for (const FString& Key : UnknownKeys)
        {
            AddWarning(OutWarnings,
                FString::Format("'{}': [Import] has no setting named '{}'. It is ignored and dropped on the next save.",
                    Path, Key));
        }
    }
    if (FName::FromRuntime(Meta.Type) == FAssetsAssetTypes::Texture && (*Root)["Sprites"].IsTable())
    {
        if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FSpriteSheet>(), &Meta.Sprites, (*Root)["Sprites"]); Read.IsError())
        {
            Meta.Sprites = FSpriteSheet();
            AddWarning(OutWarnings, FString::Format("'{}': {}. The picture has no pieces.", Path, Read.GetError().Message));
        }
    }
    return Meta;
}

TResult<TArray<uint8>> FAssetFile::LoadData(FStringView Path)
{
    const TResult<FString> Whole = FFileSystem::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    const FStringView Data = GetData(*Whole);
    TArray<uint8> Bytes;
    Bytes.Append(reinterpret_cast<const uint8*>(Data.GetData()), Data.Len());
    return Bytes;
}

TResult<TArray<uint8>> FAssetFile::ReadBytes(FStringView Path)
{
    return IsAssetPath(Path) ? LoadData(Path) : FFileSystem::ReadBinaryFile(Path);
}

TResult<FString> FAssetFile::LoadText(FStringView Path)
{
    const TResult<FString> Whole = FFileSystem::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    return FString(GetData(*Whole));
}

FStringView FAssetFile::GetData(FStringView Whole)
{
    // The data starts on the line after the mark, which follows the head's last line
    int32 Start = 0;
    while (Start <= Whole.Len())
    {
        const int32 Found = Whole.Find(DataMark, ECaseSensitivity::Sensitive, Start);
        if (Found == IndexNone)
        {
            return Whole;
        }
        const bool bLineStart = Found == 0 || Whole[Found - 1] == '\n';
        int32 After = Found + DataMark.Len();
        After += After < Whole.Len() && Whole[After] == '\r' ? 1 : 0;
        if (bLineStart && (After == Whole.Len() || Whole[After] == '\n'))
        {
            return Whole.RightChop(FMath::Min(After + 1, Whole.Len()));
        }
        Start = Found + 1;
    }
    return Whole;
}

int32 FAssetFile::GetDataLine(FStringView Whole)
{
    const FStringView Head = Whole.Left(Whole.Len() - GetData(Whole).Len());
    int32 Line = 1;
    for (int32 Index = 0; Index < Head.Len(); ++Index)
    {
        Line += Head[Index] == '\n' ? 1 : 0;
    }
    return Line;
}

TResult<void> FAssetFile::Save(FStringView Path, const FAssetMeta& Meta, FStringView Data)
{
    return FFileSystem::WriteTextFile(Path, MakeText(Meta, Data));
}

TResult<void> FAssetFile::SaveMeta(FStringView Path, const FAssetMeta& Meta)
{
    const TResult<FString> Whole = FFileSystem::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    return Save(Path, Meta, GetData(*Whole));
}

TResult<void> FAssetFile::SaveData(FStringView Path, FStringView Data)
{
    const TResult<FString> Head = FFileSystem::ReadTextFileUntil(Path, DataMark);
    ENGINE_RETURN_IF_ERROR(Head);
    return FFileSystem::WriteTextFile(Path, FString::Format("{}{}\n{}", *Head, DataMark, Data));
}

TResult<FString> FAssetFile::LoadHead(FStringView Path)
{
    return FFileSystem::ReadTextFileUntil(Path, DataMark);
}

TResult<void> FAssetFile::SaveHead(FStringView Path, FStringView Head)
{
    const TResult<FString> Whole = FFileSystem::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    return FFileSystem::WriteTextFile(Path, FString::Format("{}{}\n{}", Head, DataMark, GetData(*Whole)));
}

TResult<FAssetMeta> FAssetFile::Create(FStringView Path, FStringView Type, FStringView Data, FStringView Source)
{
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = FString(Type);
    Meta.Source = FString(Source);
    ENGINE_RETURN_IF_ERROR(Save(Path, Meta, Data));
    return Meta;
}

FString FAssetFile::MakeText(const FAssetMeta& Meta, FStringView Data)
{
    return WriteMeta(Meta) + FString(Data);
}

FString FAssetFile::WriteMeta(const FAssetMeta& Meta)
{
    FString Text = FTomlWriter::Table("Asset", true);
    Text += FTomlWriter::Line("Id", FTomlWriter::String(Meta.Id.ToString()));
    Text += FTomlWriter::Line("Type", FTomlWriter::String(Meta.Type));
    if (!Meta.Source.IsEmpty())
    {
        Text += FTomlWriter::Line("Source", FTomlWriter::String(Meta.Source));
    }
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
    Text += FString::Format("{}\n", DataMark);
    return Text;
}

FString FAssetFile::FindFile(FStringView Directory, const FAssetId& Id)
{
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory, true);
    if (Files.IsError() || !Id.IsValid())
    {
        return FString();
    }
    const FString Wanted = Id.ToString();
    for (const FString& File : *Files)
    {
        // Only the heads are read
        const TResult<FString> Head = IsAssetPath(File) ? FFileSystem::ReadTextFileUntil(File, DataMark) : TResult<FString>(FString());
        if (Head.IsOk() && Head->Contains(Wanted, ECaseSensitivity::Insensitive))
        {
            return File;
        }
    }
    return FString();
}

FImportSettings FAssetFile::FindImport(FAssetMeta& Meta)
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

bool FAssetFile::IsAssetPath(FStringView Path)
{
    return FPath::GetExtension(Path).Equals(Extension, ECaseSensitivity::Insensitive);
}

FString FAssetFile::GetPath(FStringView Directory, FStringView Name)
{
    return FPath::Combine(Directory, FString::Format("{}.{}", Name, Extension));
}

void FAssetFile::AddWarning(TArray<FString>* OutWarnings, FString Message)
{
    if (OutWarnings != nullptr)
    {
        OutWarnings->Add(MoveTemp(Message));
    }
}
