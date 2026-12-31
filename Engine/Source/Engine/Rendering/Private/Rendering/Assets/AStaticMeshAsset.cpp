#include "Rendering/Assets/AStaticMeshAsset.h"

#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

AStaticMeshAsset::AStaticMeshAsset(MVulkanAssetStore& InStore) : Store(&InStore)
{
}

AStaticMeshAsset::~AStaticMeshAsset()
{
    if (Range.IsValid())
    {
        Store->ReleaseLater(MoveTemp(Range));
    }
    if (Materials.IsValid())
    {
        Store->ReleaseLater(*Materials);
    }
}

int32 AStaticMeshAsset::FindPart(uint64 Key) const
{
    return Parts.IndexOfByPredicate([Key](const FPart& Part)
    {
        return Part.Key == Key;
    });
}

bool AStaticMeshAsset::IsWater() const
{
    for (const FSection& Section : Sections)
    {
        if (Section.Kind != EMaterialKind::Water)
        {
            return false;
        }
    }
    return !Sections.IsEmpty();
}
