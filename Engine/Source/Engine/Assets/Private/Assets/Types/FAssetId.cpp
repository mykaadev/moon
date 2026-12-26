#include "Assets/Types/FAssetId.h"

#include "Core/Toml/Types/FTomlNode.h"

TResult<void> FAssetId::Read(const FTomlNode& Table, FStringView Key, FStringView Where, FAssetId& OutId)
{
    const TOptional<FString> Text = Table[Key].GetString();
    if (!Text.IsSet())
    {
        return {};
    }
    const TOptional<FAssetId> Id = Parse(Text.GetValue());
    if (!Id.IsSet())
    {
        return MakeError("{}: the {} '{}' is not an asset id.", Where, Key, Text.GetValue());
    }
    OutId = Id.GetValue();
    return {};
}

TResult<void> FAssetId::ReadList(const FTomlNode& Table, FStringView Key, FStringView Where, TArray<FAssetId>& OutIds)
{
    for (const FString& Text : Table[Key].GetStrings())
    {
        const TOptional<FAssetId> Id = Parse(Text);
        if (!Id.IsSet())
        {
            return MakeError("{}: '{}' in {} is not an asset id.", Where, Text, Key);
        }
        OutIds.AddUnique(Id.GetValue());
    }
    return {};
}
