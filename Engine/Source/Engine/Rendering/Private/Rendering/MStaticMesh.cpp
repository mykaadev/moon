#include "Rendering/MStaticMesh.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"

MStaticMesh::MStaticMesh(MVulkanAssetStore& InStore) : Store(&InStore)
{
}

MStaticMesh::~MStaticMesh()
{
    if (Range.IsValid())
    {
        Store->ReleaseLater(*Range);
    }
}

int32 MStaticMesh::FindPart(uint64 Key) const
{
    return Parts.IndexOfByPredicate([Key](const FPart& Part)
    {
        return Part.Key == Key;
    });
}

bool MStaticMesh::IsWater() const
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
