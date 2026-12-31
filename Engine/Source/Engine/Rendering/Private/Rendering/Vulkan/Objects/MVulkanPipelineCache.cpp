#include "Rendering/Vulkan/Objects/MVulkanPipelineCache.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"

#include <cstring>

static constexpr FLogCategory LogPipelineCache = FLogCategory("PipelineCache");

// A file with more bytes than this holds mostly pipelines of shaders that changed since, so it starts again
static constexpr int32 MostBytes = 64 * 1024 * 1024;

// The file starts with a hash of the rest, as a driver may trust what it is given
static constexpr int32 HashBytes = static_cast<int32>(sizeof(uint64));

MVulkanPipelineCache::MVulkanPipelineCache(VkDevice InDevice)
    : Device(InDevice)
    , Path(FindPath())
{
    // The driver leaves out what another GPU or another version of it made
    const TArray<uint8> Loaded = Load(Path);
    VkPipelineCacheCreateInfo Info;
    Info.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO;
    Info.initialDataSize = static_cast<size_t>(Loaded.Num());
    Info.pInitialData = Loaded.GetData();
    if (vkCreatePipelineCache(Device, &Info, nullptr, &Cache) != VK_SUCCESS)
    {
        Cache = VK_NULL_HANDLE;
        return;
    }
    vkGetPipelineCacheData(Device, Cache, &SavedBytes, nullptr);
}

MVulkanPipelineCache::~MVulkanPipelineCache()
{
    if (Cache != VK_NULL_HANDLE)
    {
        Save();
        vkDestroyPipelineCache(Device, Cache, nullptr);
    }
}

FString MVulkanPipelineCache::FindPath()
{
    const TResult<FString> Folder = LPlatformPathsLibrary::GetEngineUserDirectory();
    if (Folder.IsError())
    {
        return FString();
    }
    const FString Program(LPathLibrary::GetBaseFileName(LPlatformPathsLibrary::GetExecutablePath()));
    return LPathLibrary::Combine(LPathLibrary::Combine(*Folder, "PipelineCache"), FString::Format("{}.bin", Program));
}

TArray<uint8> MVulkanPipelineCache::Load(FStringView Path)
{
    const TOptional<uint64> Size = LFileSystemLibrary::GetFileSize(Path);
    if (!Size.IsSet() || *Size <= static_cast<uint64>(HashBytes) || *Size > static_cast<uint64>(MostBytes))
    {
        return TArray<uint8>();
    }
    const TResult<TArray<uint8>> File = LFileSystemLibrary::ReadBinaryFile(Path);
    if (File.IsError() || File->Num() <= HashBytes)
    {
        return TArray<uint8>();
    }
    uint64 Hash = 0;
    std::memcpy(&Hash, File->GetData(), sizeof(Hash));
    TArray<uint8> Bytes;
    Bytes.Append(File->GetData() + HashBytes, File->Num() - HashBytes);
    return LHashLibrary::Bytes(0, Bytes) == Hash ? Bytes : TArray<uint8>();
}

void MVulkanPipelineCache::Save()
{
    size_t Count = 0;
    if (Path.IsEmpty() || vkGetPipelineCacheData(Device, Cache, &Count, nullptr) != VK_SUCCESS || Count <= SavedBytes)
    {
        return;
    }
    TArray<uint8> Bytes;
    Bytes.SetNum(static_cast<int32>(Count));
    if (vkGetPipelineCacheData(Device, Cache, &Count, Bytes.GetData()) != VK_SUCCESS)
    {
        return;
    }
    Bytes.SetNum(static_cast<int32>(Count));
    const uint64 Hash = LHashLibrary::Bytes(0, Bytes);
    TArray<uint8> File;
    File.SetNum(HashBytes);
    std::memcpy(File.GetData(), &Hash, sizeof(Hash));
    File.Append(Bytes.GetData(), Bytes.Num());
    if (const TResult<void> Written = LFileSystemLibrary::WriteBinaryFile(Path, File); Written.IsError())
    {
        LLogLibrary::Warning(LogPipelineCache, "The next start takes longer: {}", Written.GetError().Message);
        return;
    }
    SavedBytes = Count;
}
