#include "EditorFramework/Properties/Objects/MMixedValues.h"

#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertyChangesLibrary.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

MMixedValues::MMixedValues(const FStructInfo& InStruct, const void* InObject, TFunction<TArray<const void*>()> InFindOthers)
    : Struct(InStruct)
    , Object(InObject)
    , FindOthers(MoveTemp(InFindOthers))
{
}

bool MMixedValues::Contains(FStringView Path)
{
    if (!bFound)
    {
        Others = FindOthers();
        Paths = LPropertyChangesLibrary::FindMixed(Struct, Object, Others);
        bFound = true;
    }
    if (!IsInMixed(Path))
    {
        return Paths.Contains(FString(Path));
    }

    // The others may not have this value, or have it in an object of another type
    const TResult<FPropertyTarget> Own = LPropertyPathsLibrary::Find(Struct, const_cast<void*>(Object), Path);
    for (const void* const Other : Others)
    {
        const TResult<FPropertyTarget> Theirs = LPropertyPathsLibrary::Find(Struct, const_cast<void*>(Other), Path);
        if (Own.IsOk() && Theirs.IsOk() && LPropertyChangesLibrary::IsMixed(*Own->Property, Own->Object, Theirs->Object))
        {
            return true;
        }
    }
    return false;
}

void MMixedValues::Forget()
{
    bFound = false;
}

void MMixedValues::SetHooks(
    FPropertyGridContext& Context, const TSharedPtr<MMixedValues>& Mixed, FStringView Name, TArray<FString>& Revealed)
{
    const FString Prefix = FString::Format("{}.", Name);
    Context.IsMixed = [Mixed, Prefix, &Revealed](FStringView Path)
    {
        return Mixed->Contains(Path) && !Revealed.Contains(FString::Format("{}{}", Prefix, Path));
    };
    Context.IsRevealedMixed = [Mixed, Prefix, &Revealed](FStringView Path)
    {
        return Mixed->Contains(Path) && Revealed.Contains(FString::Format("{}{}", Prefix, Path));
    };
    Context.OnRevealMixed = [Prefix, &Revealed](FStringView Path)
    {
        Revealed.AddUnique(FString::Format("{}{}", Prefix, Path));
    };
}

bool MMixedValues::IsInMixed(FStringView Path) const
{
    return Paths.ContainsByPredicate([Path](const FString& Mixed)
    {
        return Path.Len() > Mixed.Len() && Path.StartsWith(Mixed) && (Path[Mixed.Len()] == '.' || Path[Mixed.Len()] == '[');
    });
}
