#include "Assets/Libraries/LAssetFileLibrary.h"

#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Toml/Libraries/LTomlWriterLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"

TResult<FAssetMeta> LAssetFileLibrary::LoadMeta(FStringView Path, TArray<FString>* OutWarnings)
{
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFileUntil(Path, DataMark);
    ENGINE_RETURN_IF_ERROR(Text);
    return ParseMeta(*Text, Path, OutWarnings);
}

FAssetMeta LAssetFileLibrary::LoadMetaOf(FStringView Path)
{
    TResult<FAssetMeta> Read = LFileSystemLibrary::IsFile(Path) ? LoadMeta(Path) : TResult<FAssetMeta>(FAssetMeta());
    return Read.IsOk() ? Read.StealValue() : FAssetMeta();
}

TResult<FAssetMeta> LAssetFileLibrary::ParseMeta(FStringView Text, FStringView Path, TArray<FString>* OutWarnings)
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
        const TResult<void> Read = LPropertyTextLibrary::Read(*Import.Struct, Import.Values, (*Root)["Import"], &UnknownKeys);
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
        if (const TResult<void> Read = LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<FSpriteSheet>(), &Meta.Sprites, (*Root)["Sprites"]); Read.IsError())
        {
            Meta.Sprites = FSpriteSheet();
            AddWarning(OutWarnings, FString::Format("'{}': {}. The picture has no pieces.", Path, Read.GetError().Message));
        }
    }
    return Meta;
}

TResult<TArray<uint8>> LAssetFileLibrary::LoadData(FStringView Path)
{
    const TResult<FString> Whole = LFileSystemLibrary::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    const FStringView Data = GetData(*Whole);
    TArray<uint8> Bytes;
    Bytes.Append(reinterpret_cast<const uint8*>(Data.GetData()), Data.Len());
    return Bytes;
}

TResult<TArray<uint8>> LAssetFileLibrary::ReadBytes(FStringView Path)
{
    return IsAssetPath(Path) ? LoadData(Path) : LFileSystemLibrary::ReadBinaryFile(Path);
}

TResult<FString> LAssetFileLibrary::LoadText(FStringView Path)
{
    const TResult<FString> Whole = LFileSystemLibrary::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    return FString(GetData(*Whole));
}

FStringView LAssetFileLibrary::GetData(FStringView Whole)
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
            return Whole.RightChop(LMathLibrary::Min(After + 1, Whole.Len()));
        }
        Start = Found + 1;
    }
    return Whole;
}

int32 LAssetFileLibrary::GetDataLine(FStringView Whole)
{
    const FStringView Head = Whole.Left(Whole.Len() - GetData(Whole).Len());
    int32 Line = 1;
    for (int32 Index = 0; Index < Head.Len(); ++Index)
    {
        Line += Head[Index] == '\n' ? 1 : 0;
    }
    return Line;
}

TResult<void> LAssetFileLibrary::Save(FStringView Path, const FAssetMeta& Meta, FStringView Data)
{
    return LFileSystemLibrary::WriteTextFile(Path, MakeText(Meta, Data));
}

TResult<void> LAssetFileLibrary::SaveMeta(FStringView Path, const FAssetMeta& Meta)
{
    const TResult<FString> Whole = LFileSystemLibrary::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    return Save(Path, Meta, GetData(*Whole));
}

TResult<void> LAssetFileLibrary::SaveData(FStringView Path, FStringView Data)
{
    const TResult<FString> Head = LFileSystemLibrary::ReadTextFileUntil(Path, DataMark);
    ENGINE_RETURN_IF_ERROR(Head);
    return LFileSystemLibrary::WriteTextFile(Path, FString::Format("{}{}\n{}", *Head, DataMark, Data));
}

TResult<FString> LAssetFileLibrary::LoadHead(FStringView Path)
{
    return LFileSystemLibrary::ReadTextFileUntil(Path, DataMark);
}

TResult<void> LAssetFileLibrary::SaveHead(FStringView Path, FStringView Head)
{
    const TResult<FString> Whole = LFileSystemLibrary::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Whole);
    return LFileSystemLibrary::WriteTextFile(Path, FString::Format("{}{}\n{}", Head, DataMark, GetData(*Whole)));
}

TResult<FAssetMeta> LAssetFileLibrary::Create(FStringView Path, FStringView Type, FStringView Data, FStringView Source)
{
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = FString(Type);
    Meta.Source = FString(Source);
    ENGINE_RETURN_IF_ERROR(Save(Path, Meta, Data));
    return Meta;
}

FString LAssetFileLibrary::MakeText(const FAssetMeta& Meta, FStringView Data)
{
    return FString::Format("{}{}\n{}", WriteMeta(Meta), DataMark, Data);
}

FString LAssetFileLibrary::WriteMeta(const FAssetMeta& Meta)
{
    FString Text = LTomlWriterLibrary::Table("Asset", true);
    Text += LTomlWriterLibrary::Line("Id", LTomlWriterLibrary::String(Meta.Id.ToString()));
    Text += LTomlWriterLibrary::Line("Type", LTomlWriterLibrary::String(Meta.Type));
    if (!Meta.Source.IsEmpty())
    {
        Text += LTomlWriterLibrary::Line("Source", LTomlWriterLibrary::String(Meta.Source));
    }
    FAssetMeta Written = Meta;
    if (const FImportSettings Import = FindImport(Written); Import.Struct != nullptr)
    {
        const FString Changed = LPropertyTextLibrary::Write(*Import.Struct, Import.Values);
        if (!Changed.IsEmpty())
        {
            Text += LTomlWriterLibrary::Table("Import");
            Text += Changed;
        }
    }
    if (const FString Sprites = LPropertyTextLibrary::Write(LReflectionLibrary::GetStruct<FSpriteSheet>(), &Meta.Sprites, false, "Sprites"); !Sprites.IsEmpty())
    {
        Text += LTomlWriterLibrary::Table("Sprites");
        Text += Sprites;
    }
    return Text;
}

FString LAssetFileLibrary::FindFile(FStringView Directory, const FAssetId& Id)
{
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Directory, true);
    if (Files.IsError() || !Id.IsValid())
    {
        return FString();
    }
    const FString Wanted = Id.ToString();
    for (const FString& File : *Files)
    {
        // Only the heads are read
        const TResult<FString> Head = IsAssetPath(File) ? LFileSystemLibrary::ReadTextFileUntil(File, DataMark) : TResult<FString>(FString());
        if (Head.IsOk() && Head->Contains(Wanted, ECaseSensitivity::Insensitive))
        {
            return File;
        }
    }
    return FString();
}

FImportSettings LAssetFileLibrary::FindImport(FAssetMeta& Meta)
{
    FImportSettings Settings;
    const FName Type = FName::FromRuntime(Meta.Type);
    if (Type == FAssetsAssetTypes::Mesh)
    {
        Settings.Struct = &LReflectionLibrary::GetStruct<FMeshImportSettings>();
        Settings.Values = &Meta.MeshImport;
    }
    else if (Type == FAssetsAssetTypes::Texture)
    {
        Settings.Struct = &LReflectionLibrary::GetStruct<FTextureImportSettings>();
        Settings.Values = &Meta.TextureImport;
    }
    return Settings;
}

bool LAssetFileLibrary::IsAssetPath(FStringView Path)
{
    return LPathLibrary::GetExtension(Path).Equals(Extension, ECaseSensitivity::Insensitive);
}

FString LAssetFileLibrary::GetPath(FStringView Directory, FStringView Name)
{
    return LPathLibrary::Combine(Directory, FString::Format("{}.{}", Name, Extension));
}

void LAssetFileLibrary::AddWarning(TArray<FString>* OutWarnings, FString Message)
{
    if (OutWarnings != nullptr)
    {
        OutWarnings->Add(MoveTemp(Message));
    }
}
