// Groups of what is placed in the world, which are tested before their members. It does not know what a member is
module SceneGroups;

import Common;
import Culling;
import ShadowPages;

// The most members that one group holds
public static const uint MostGroupMembers = 64;

// What FindMember gives where a group has no member
public static const uint NoMember = 0xFFFFFFFF;

// Up to 64 things that stand close together
public struct FSceneGroup
{
    // The sphere around all of them, relative to the world's origin
    public float3 Center;
    public float Radius;

    // The radius of the largest of them
    public float LargestRadius;

    // Every flag that one of them has
    public uint Kinds;

    // How many there are, and their numbers; 0 for a free group
    public uint Count;
    public uint Unused;
    public uint Members[MostGroupMembers];
};

// One group whose members are to be tested
public struct FGroupTask
{
    public uint Group;

    // The views that may show some of them, a bit for each: the first for the camera, then the levels of shadow pages
    public uint Views;
};

// The groups that the camera, or the levels of shadow pages, may show
public struct FGroupList
{
    public FGroupTask* Tasks;

    // Starts a group of threads for each task
    public FClusterDispatch* Dispatch;
};

// What the test of groups reads and writes in one frame of one view
public struct FGroupWork
{
    public FSceneGroup* Groups;
    public FGroupList Camera;
    public FGroupList Shadows;

    // How many group records there are, free ones too
    public uint Count;

    // 1 to pass every group on to the camera, to see what it culls
    public uint ShowCulled;
};

// Adds Group, which the views Views may show, to List
public void AddGroup(FGroupList List, uint Group, uint Views)
{
    FGroupTask Task;
    Task.Group = Group;
    Task.Views = Views;
    List.Tasks[TakePlaces(List.Dispatch, 1, 1)] = Task;
}

// The member that thread Local of thread group ThreadGroup tests, started by List, or NoMember. Views are those of its task
public uint FindMember(FSceneGroup* Groups, FGroupList List, uint3 ThreadGroup, uint Local, out uint Views)
{
    Views = 0;
    const uint Place = ThreadGroup.y * MostGroupsAcross + ThreadGroup.x;

    // The last row of thread groups is seldom full
    if (Place >= List.Dispatch->Used)
    {
        return NoMember;
    }
    const FGroupTask Task = List.Tasks[Place];
    if (Local >= Groups[Task.Group].Count)
    {
        return NoMember;
    }
    Views = Task.Views;
    return Groups[Task.Group].Members[Local];
}

// True when View may show a member of Group whose sphere, relative to the eye, is Sphere
public bool MayShowGroup(FCullView View, FShadowPages* Shadows, FSceneGroup* Group, float4 Sphere)
{
    const float Nearest = max(length(Sphere.xyz) - Sphere.w, 0.0);
    return (Group->Kinds & View.FlagMatch) == View.FlagMatch
           && Group->LargestRadius >= View.LeastSize * GetPixelSize(View, Nearest) && IsInView(View, Shadows, Sphere);
}
