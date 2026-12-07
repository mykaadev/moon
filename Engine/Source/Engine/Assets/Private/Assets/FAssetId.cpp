#include "Assets/FAssetId.h"

#include "Toml/FTomlNode.h"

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
