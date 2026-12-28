// Culling of groups: finds the groups of what is placed that a view may show, whose members are tested after it

import Common;
import Culling;
import SceneGroups;
import ShadowPages;

struct FGroupCullConstants
{
    // The eye, relative to the world's origin
    float3 Eye;

    // 0 to cull every view once; 1 and 2 for occlusion culling's passes
    uint Pass;

    FGroupWork* Work;
    FCullView* Views;

    // What occlusion culling's second pass tests against; null without it
    FOcclusion* Occlusion;

    // The pages of the sun's shadow map; null without shadows
    FShadowPages* Shadows;

    // Where culling counts what it lets through; null for no count
    FCullCounts* Counts;
};

[[vk::push_constant]]
ConstantBuffer<FGroupCullConstants> Constants;

// The sphere of Group, relative to the eye
float4 GetSphere(FSceneGroup* Group)
{
    return float4(Group->Center - Constants.Eye, Group->Radius);
}

// The camera
[shader("compute")]
[numthreads(64, 1, 1)]
void GroupCullMain(uint3 Thread : SV_DispatchThreadID)
{
    FGroupWork* Work = Constants.Work;
    if (Thread.x >= Work->Count || Work->Groups[Thread.x].Count == 0)
    {
        return;
    }
    FSceneGroup* Group = &Work->Groups[Thread.x];
    const float4 Sphere = GetSphere(Group);
    if (Work->ShowCulled == 0)
    {
        if (!MayShowGroup(Constants.Views[0], Constants.Shadows, Group, Sphere))
        {
            return;
        }
        if (Constants.Pass == 2 && IsOccluded(Constants.Occlusion, Constants.Eye, Sphere))
        {
            if (Constants.Counts != nullptr)
            {
                InterlockedAdd(Constants.Counts->Occluded, Group->Count);
            }
            return;
        }
    }
    if (Constants.Counts != nullptr)
    {
        InterlockedAdd(Constants.Counts->Groups, 1);
    }
    AddGroup(Work->Camera, Thread.x, 1);
}

// The levels of shadow pages that draw something this frame
[shader("compute")]
[numthreads(64, 1, 1)]
void ShadowGroupCullMain(uint3 Thread : SV_DispatchThreadID)
{
    FGroupWork* Work = Constants.Work;
    if (Thread.x >= Work->Count || Work->Groups[Thread.x].Count == 0)
    {
        return;
    }
    FSceneGroup* Group = &Work->Groups[Thread.x];
    const float4 Sphere = GetSphere(Group);
    FShadowPages* Shadows = Constants.Shadows;
    uint Views = 0;
    for (uint Place = 0; Place < Shadows.Counts->DrawnLevelCount; ++Place)
    {
        const uint View = 1 + Shadows.Counts->DrawnLevels[Place];
        Views |= MayShowGroup(Constants.Views[View], Shadows, Group, Sphere) ? 1u << View : 0;
    }
    if (Views == 0)
    {
        return;
    }
    if (Constants.Counts != nullptr)
    {
        InterlockedAdd(Constants.Counts->ShadowGroups, 1);
    }
    AddGroup(Work->Shadows, Thread.x, Views);
}
