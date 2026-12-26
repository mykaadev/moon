#include "Authoring/Commands/Types/FValuePath.h"

FString FValuePath::ToText(bool bIndices) const
{
    const FString Before = Outer != nullptr ? Outer->ToText(bIndices) : FString();
    if (Index != IndexNone)
    {
        return bIndices ? FString::Format("{}[{}]", Before, Index) : Before;
    }
    return Before.IsEmpty() ? FString(Key) : FString::Format("{}.{}", Before, Key);
}
