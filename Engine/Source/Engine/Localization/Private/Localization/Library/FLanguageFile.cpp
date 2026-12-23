#include "Localization/Library/FLanguageFile.h"

#include "Assets/MAssetRegistry.h"
#include "Localization/FLocalizationAssetTypes.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

// The table with the code and the name, and the one that holds a table for each text
static constexpr FStringView HeadTable = "Language";
static constexpr FStringView TextsTable = "Texts";

TResult<FLanguage> FLanguageFile::Load(const MAssetRegistry& Assets, FAssetId Id)
{
    const TResult<FString> Text = Assets.LoadText(Id, FLocalizationAssetTypes::Language);
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(*Text, GetFileName(Assets, Id));
}

TResult<FLanguage> FLanguageFile::LoadHead(const MAssetRegistry& Assets, FAssetId Id)
{
    const TResult<FString> Text = Assets.LoadText(Id, FLocalizationAssetTypes::Language);
    ENGINE_RETURN_IF_ERROR(Text);
    return ParseHead(*Text, GetFileName(Assets, Id));
}

FString FLanguageFile::GetFileName(const MAssetRegistry& Assets, FAssetId Id)
{
    const FAssetEntry* const Entry = Assets.FindAsset(Id);
    return Entry != nullptr ? Assets.GetDisplayPath(*Entry) : Id.ToString();
}

TResult<FLanguage> FLanguageFile::Parse(FStringView Text, FStringView FileName)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, FileName);
    ENGINE_RETURN_IF_ERROR(Root);
    for (const FString& Key : Root->GetKeysInOrder())
    {
        if (Key != HeadTable && Key != TextsTable)
        {
            return MakeError("{} has the unknown key '{}'. A language file has [{}], and a table for each text, such as [{}.\"Hud.Title\"].", FileName, Key, HeadTable, TextsTable);
        }
    }
    FLanguage Language;
    if (const FTomlNode Head = (*Root)[HeadTable]; Head.IsValid())
    {
        ENGINE_RETURN_IF_ERROR(ReadTable(FReflection::GetStruct<FLanguage>(), &Language, Head, FString::Format("{}: [{}]", FileName, HeadTable)));
    }
    if (Language.Code.IsEmpty())
    {
        return MakeError("{}: [{}] has no Code. Write the code of its language, such as Code = \"fr\".", FileName, HeadTable);
    }
    const FTomlNode Texts = (*Root)[TextsTable];
    for (const FString& Id : Texts.GetKeys())
    {
        const FString Where = FString::Format("{}: the text '{}'", FileName, Id);
        if (!Id.Contains(".") && !Id.Contains("#"))
        {
            // A dot outside of quotes begins a table inside the table
            return MakeError("{} has no category. Write the whole id in quotes, such as [{}.\"{}.Title\"].", Where, TextsTable, Id);
        }
        const FTomlNode Table = Texts[Id];
        if (!Table.IsTable())
        {
            return MakeError("{} must be a table, such as [{}.{}].", Where, TextsTable, FTomlWriter::Key(Id));
        }
        FLanguageText& Entry = Language.Texts.Emplace();
        Entry.Id = Id;
        ENGINE_RETURN_IF_ERROR(ReadTable(FReflection::GetStruct<FLanguageText>(), &Entry, Table, Where));
    }
    return Language;
}

TResult<FLanguage> FLanguageFile::ParseHead(FStringView Text, FStringView FileName)
{
    // Write puts the texts last. A game reads the head of each language at its start, and the texts of only one
    const int32 Texts = Text.Find(FString::Format("\n[{}", TextsTable));
    if (Texts != IndexNone)
    {
        if (TResult<FLanguage> Head = Parse(Text.Left(Texts + 1), FileName); Head.IsOk())
        {
            return Head;
        }
    }
    return Parse(Text, FileName);
}

FString FLanguageFile::Write(const FLanguage& Language, FStringView Comment)
{
    FString Text = FString(Comment);
    Text += FTomlWriter::Table(HeadTable, Text.IsEmpty());
    Text += FPropertyText::Write(FReflection::GetStruct<FLanguage>(), &Language);
    TArray<const FLanguageText*> Sorted;
    for (const FLanguageText& Entry : Language.Texts)
    {
        Sorted.Add(&Entry);
    }
    Sorted.Sort([](const FLanguageText* A, const FLanguageText* B)
    {
        return A->Id < B->Id;
    });
    for (const FLanguageText* const Entry : Sorted)
    {
        Text += FTomlWriter::Table(FString::Format("{}.{}", TextsTable, FTomlWriter::Key(Entry->Id)));
        Text += FPropertyText::Write(FReflection::GetStruct<FLanguageText>(), Entry);
    }
    return Text;
}

TResult<void> FLanguageFile::ReadTable(const FStructInfo& Struct, void* Object, const FTomlNode& Table, FStringView Where)
{
    TArray<FString> UnknownKeys;
    if (const TResult<void> Read = FPropertyText::Read(Struct, Object, Table, &UnknownKeys); Read.IsError())
    {
        return MakeError("{}: {}", Where, Read.GetError().Message);
    }
    if (!UnknownKeys.IsEmpty())
    {
        return MakeError("{} has the unknown key '{}'.", Where, UnknownKeys[0]);
    }
    return {};
}
