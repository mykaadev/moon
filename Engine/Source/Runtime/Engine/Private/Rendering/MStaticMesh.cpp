#include "Rendering/MStaticMesh.h"

#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"

MStaticMesh::MStaticMesh(MVulkanDevice& InDevice)
    : Device(&InDevice)
{
}

MStaticMesh::~MStaticMesh()
{
    if (Range.IsValid())
    {
        Device->ReleaseLater(*Range);
    }
}

int32 MStaticMesh::ChooseLod(float ScreenSize, float Bias, int32 LodCount)
{
    // The same steps as the culling shader takes, so both pick the same level
    static constexpr float Ln2 = 0.69314718f;
    const float Size = ScreenSize * FMath::Exp(-Bias * Ln2);
    float Threshold = 0.25f;
    int32 Lod = 0;
    while (Lod + 1 < LodCount && Size < Threshold)
    {
        ++Lod;
        Threshold *= 0.5f;
    }
    return Lod;
}
