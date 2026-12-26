#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogDataFiles = FLogCategory("Assets");

TResult<const FStructInfo*> LDataFilesLibrary::FindStruct(const MComponentRegistry& Types, FStringView Text, FStringView Name)
{
    const TResult<TArray<FString>> Tables = LPropertyTextLibrary::GetTableNames(Text);
    if (Tables.IsError())
    {
        return MakeError("Cannot read '{}': {}", Name, Tables.GetError().Message);
    }
    const FStructInfo* const Struct = Tables->Num() == 1 ? Types.FindStruct((*Tables)[0]) : nullptr;
    if (Struct == nullptr)
    {
        return MakeError("'{}' needs one table, named after a struct that the game registered, such as [{}].", Name,
            Types.GetStructs().IsEmpty() ? FString("ShipGameSettings") : MComponentRegistry::GetKey(*Types.GetStructs()[0]));
    }
    return Struct;
}

TResult<void> LDataFilesLibrary::Read(const FStructInfo& Struct, void* OutValues, FStringView Text, FStringView Name)
{
    TArray<FString> Unknown;
    const TResult<void> Read = LPropertyTextLibrary::ReadDocument(Struct, OutValues, Text, MComponentRegistry::GetKey(Struct), &Unknown);
    if (Read.IsError())
    {
        return MakeError("Cannot read '{}': {}", Name, Read.GetError().Message);
    }
    for (const FString& Key : Unknown)
    {
        LLogLibrary::Warning(LogDataFiles, "'{}' has '{}', which {} does not have. The value is ignored; check its spelling.", Name, Key, Struct.DisplayName);
    }
    for (const FPropertyProblem& Problem : LPropertyTextLibrary::FindProblems(Struct, OutValues))
    {
        LLogLibrary::Warning(LogDataFiles, "'{}': {} {}. It has no effect; saving the file keeps it.", Name, Problem.Path, Problem.Message);
    }
    return {};
}

FString LDataFilesLibrary::Write(const FStructInfo& Struct, const void* Values, FStringView Before)
{
    return FString::Format("{}{}", FTomlNode::ReadComment(Before),
        LPropertyTextLibrary::WriteDocument(Struct, Values, MComponentRegistry::GetKey(Struct)));
}
