#include "Authoring/Commands/Libraries/LPropertyCommandsLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"

FCommandTable LPropertyCommandsLibrary::List(const FStructInfo& Struct, const void* Object)
{
    FCommandTable Table;
    Table.Columns = {"Property", "Value"};
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        Table.Rows.Add({FString(Property.Name), Write(Property, Property.GetAddress(const_cast<void*>(Object)))});
    }
    return Table;
}

FString LPropertyCommandsLibrary::Write(const FPropertyTarget& Target)
{
    return Write(*Target.Property, Target.Property->GetAddress(Target.Object));
}

FString LPropertyCommandsLibrary::Write(const FPropertyInfo& Property, const void* Value)
{
    return Property.Type == EPropertyType::Struct ? LPropertyTextLibrary::WriteInlineTable(*Property.Struct, Value)
                                                  : LPropertyTextLibrary::WriteValue(Property, Value);
}

TResult<FCommandResult> LPropertyCommandsLibrary::Get(const FStructInfo& Struct, void* Object, FStringView Path)
{
    FCommandResult Result;
    if (Path.IsEmpty())
    {
        Result.Table = List(Struct, Object);
        return Result;
    }
    const TResult<FPropertyTarget> Target = LPropertyPathsLibrary::Find(Struct, Object, Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (Target->Property->Type == EPropertyType::Struct)
    {
        Result.Table = List(*Target->Property->Struct, Target->Property->GetAddress(Target->Object));
        return Result;
    }
    Result.Message = Write(*Target);
    return Result;
}

TResult<void> LPropertyCommandsLibrary::Set(const FPropertyTarget& Target, FStringView Path, FStringView Text)
{
    const FPropertyInfo& Property = *Target.Property;
    void* const Value = Property.GetAddress(Target.Object);

    // Reading into a struct that fails changes nothing by itself
    const bool bStruct = Property.Type == EPropertyType::Struct;
    const FString Old = bStruct ? FString() : LPropertyTextLibrary::WriteValue(Property, Value);
    const TArray<FPropertyProblem> Before = LPropertyTextLibrary::FindProblems(Property, Value, Path);
    const TResult<void> Read = LPropertyTextLibrary::ReadValue(Property, Value, Text);
    TResult<void> Kept = Read.IsError() ? Read : LWorldCommandsLibrary::CheckLimits(Property, Value, Path);
    if (Kept.IsOk())
    {
        // Text that a file held may stay, but a command adds none that nothing can read
        const TArray<FPropertyProblem> After = LPropertyTextLibrary::FindProblems(Property, Value, Path);
        if (After.Num() > Before.Num())
        {
            Kept = MakeError("{} {}.", After.Last().Path, After.Last().Message);
        }
    }
    if (Kept.IsError() && !bStruct)
    {
        (void)LPropertyTextLibrary::ReadValue(Property, Value, Old);
    }
    return Kept;
}

TResult<FString> LPropertyCommandsLibrary::ReadWords(const MAssetRegistry& Assets, const FPropertyInfo& Property, const FString& Text)
{
    const bool bWord = Property.Type == EPropertyType::String || Property.Type == EPropertyType::Enum;
    if (bWord && !Text.StartsWith("\"") && !Text.StartsWith("'"))
    {
        return LPropertyTextLibrary::Quote(Text);
    }
    const bool bQuoted = Text.Len() >= 2 && (Text.StartsWith("\"") || Text.StartsWith("'")) && Text[0] == Text[Text.Len() - 1];
    const FString Unquoted = bQuoted ? FString(Text.View().Mid(1, Text.Len() - 2)) : Text;
    if (Property.Type != EPropertyType::AssetId || Unquoted.IsEmpty())
    {
        return Text;
    }
    if (FAssetId::Parse(Unquoted).IsSet())
    {
        return FString::Format("\"{}\"", Unquoted);
    }
    const TResult<FAssetEntry> Named = Property.AssetType.IsEmpty() ? Assets.Resolve(Unquoted) : Assets.Resolve(Unquoted, FName::FromRuntime(Property.AssetType));
    ENGINE_RETURN_IF_ERROR(Named);
    return FString::Format("\"{}\"", Named->Id.ToString());
}
