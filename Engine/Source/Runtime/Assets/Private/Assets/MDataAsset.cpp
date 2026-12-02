#include "Assets/MDataAsset.h"

#include "FileSystem/Library/FFileSystem.h"

#include <toml.hpp>

#include <string>

// Copies the values of a TOML table into an MDataAsset under dotted keys
class FDataAssetReader final
{
public: // Functions
    FDataAssetReader() = delete;

    /** Adds every value of Table, with keys starting with Prefix */
    static void ReadTable(const toml::table& Table, const FString& Prefix, TMap<FString, FString>& Strings,
        TMap<FString, double>& Numbers, TMap<FString, bool>& Bools)
    {
        for (toml::table::const_iterator Entry = Table.cbegin(); Entry != Table.cend(); ++Entry)
        {
            const toml::key& Key = Entry->first;
            const toml::node& Node = Entry->second;
            const FString Name = Prefix.IsEmpty()
                ? FString(std::string(Key.str()))
                : FString::Format("{}.{}", Prefix, std::string_view(Key.str()));

            if (const toml::table* const Child = Node.as_table())
            {
                ReadTable(*Child, Name, Strings, Numbers, Bools);
            }
            else if (const toml::value<std::string>* const Text = Node.as_string())
            {
                Strings.Add(Name, FString(Text->get()));
            }
            else if (const toml::value<double>* const Floating = Node.as_floating_point())
            {
                Numbers.Add(Name, Floating->get());
            }
            else if (const toml::value<int64_t>* const Whole = Node.as_integer())
            {
                Numbers.Add(Name, static_cast<double>(Whole->get()));
            }
            else if (const toml::value<bool>* const Flag = Node.as_boolean())
            {
                Bools.Add(Name, Flag->get());
            }
        }
    }
};

TResult<MDataAsset> MDataAsset::Load(FStringView FilePath)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(FilePath);
    if (Text.IsError())
    {
        return Text.GetError();
    }

    const toml::parse_result Parsed = toml::parse(Text.GetValue().ToStdString(), FString(FilePath).ToStdString());
    if (!Parsed)
    {
        return MakeError("{}:{}: {}.", FilePath, Parsed.error().source().begin.line, Parsed.error().description());
    }

    MDataAsset Data;
    Data.FilePath = FString(FilePath);
    FDataAssetReader::ReadTable(Parsed.table(), FString(), Data.Strings, Data.Numbers, Data.Bools);
    return Data;
}

TResult<FAssetId> MDataAsset::GetAssetId(FStringView Key) const
{
    const TResult<FString> Text = GetString(Key);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    const TOptional<FAssetId> Id = FAssetId::Parse(Text.GetValue());
    if (!Id.IsSet() || !Id->IsValid())
    {
        return MakeError("'{}': the value of {} is '{}', which is not an asset id.", FilePath, Key, Text.GetValue());
    }
    return Id.GetValue();
}

TResult<FString> MDataAsset::GetString(FStringView Key) const
{
    if (const FString* const Value = Strings.Find(FString(Key)))
    {
        return *Value;
    }
    return MakeError("'{}' has no text value named {}. Add it to the file.", FilePath, Key);
}

TResult<double> MDataAsset::GetNumber(FStringView Key) const
{
    if (const double* const Value = Numbers.Find(FString(Key)))
    {
        return *Value;
    }
    return MakeError("'{}' has no number named {}. Add it to the file.", FilePath, Key);
}

TResult<bool> MDataAsset::GetBool(FStringView Key) const
{
    if (const bool* const Value = Bools.Find(FString(Key)))
    {
        return *Value;
    }
    return MakeError("'{}' has no true or false value named {}. Add it to the file.", FilePath, Key);
}

bool MDataAsset::Contains(FStringView Key) const
{
    const FString Name(Key);
    return Strings.Contains(Name) || Numbers.Contains(Name) || Bools.Contains(Name);
}
