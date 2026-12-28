#include "Rendering/MaterialGraphs/Libraries/LMaterialCookLibrary.h"

#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/Objects/MShaderCompile.h"
#include "Shaders/GraphVersion.spv.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

/** How long to wait before the compiler is asked again, in seconds */
static constexpr double CompilerPause = 0.01;

TResult<FMaterialCode> LMaterialCookLibrary::ReadGraph(const MAssetRegistry& Assets, FAssetId Id)
{
    const TResult<FString> Text = Assets.LoadText(Id, FMaterialGraph::AssetType);
    ENGINE_RETURN_IF_ERROR(Text);
    const FString Name = Assets.GetDisplayPath(*Assets.FindAsset(Id));
    FMaterialGraph Graph;
    ENGINE_RETURN_IF_ERROR(LDataFilesLibrary::Read(LReflectionLibrary::GetStruct<FMaterialGraph>(), &Graph, *Text, Name));
    FMaterialCode Code = MMaterialWriter::Write(Graph);
    if (!Code.Problems.IsEmpty())
    {
        const FGraphProblem& First = Code.Problems[0];
        return MakeError("{}: {}{}", Name, First.Part.IsEmpty() ? FString() : FString::Format("the node {}: ", First.Part), First.Message);
    }
    return Code;
}

uint64 LMaterialCookLibrary::GetGameKey(FStringView Text)
{
    const uint64 Version =
        LHashLibrary::Bytes(0, TArrayView<const uint8>(reinterpret_cast<const uint8*>(GraphVersionSpirv), static_cast<int32>(sizeof(GraphVersionSpirv))));
    return LHashLibrary::Bytes(Version, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Text.GetData()), Text.Len()));
}

TResult<FString> LMaterialCookLibrary::GetFile(const MAssetRegistry& Assets, const FAssetEntry& Entry, FStringView Directory)
{
    const TResult<FMaterialCode> Code = ReadGraph(Assets, Entry.Id);
    ENGINE_RETURN_IF_ERROR(Code);
    return LCookedFileLibrary::GetPath(Directory, GetGameKey(Code->Text), Extension);
}

TResult<void> LMaterialCookLibrary::Cook(const MAssetRegistry& Assets, const FAssetEntry& Entry, FStringView Directory)
{
    const TResult<FMaterialCode> Code = ReadGraph(Assets, Entry.Id);
    ENGINE_RETURN_IF_ERROR(Code);
    const TResult<TUniquePtr<MShaderCompile>> Compile = MShaderCompile::StartText(Code->Text);
    ENGINE_RETURN_IF_ERROR(Compile);
    TOptional<TResult<TArray<uint32>>> Spirv = Compile.GetValue()->TakeResult();
    while (!Spirv.IsSet())
    {
        LSystemLibrary::Sleep(CompilerPause);
        Spirv = Compile.GetValue()->TakeResult();
    }
    ENGINE_RETURN_IF_ERROR(Spirv.GetValue());
    return Save(LCookedFileLibrary::GetPath(Directory, GetGameKey(Code->Text), Extension), Spirv->GetValue());
}

TResult<void> LMaterialCookLibrary::Save(FStringView Path, TArrayView<const uint32> Spirv)
{
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Path)));
    return LFileSystemLibrary::WriteBinaryFile(Path, TArrayView<const uint8>(reinterpret_cast<const uint8*>(Spirv.GetData()), Spirv.Num() * 4));
}
