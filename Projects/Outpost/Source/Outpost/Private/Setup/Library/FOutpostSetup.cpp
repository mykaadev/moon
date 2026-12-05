#include "Setup/Library/FOutpostSetup.h"

#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Prefabs/MPrefabLibrary.h"

TResult<FOutpostGameComponent> FOutpostSetup::FindSettings(const MAssetRegistry& Registry, MPrefabLibrary& Prefabs)
{
    // The settings live on a prefab's root, so the game finds them by their type, not by a name
    TOptional<FOutpostGameComponent> Found;
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        if (Entry.Type != EAssetType::Prefab)
        {
            continue;
        }
        const MEntity Root = Prefabs.FindPath(Entry.Id, "");
        const FOutpostGameComponent* const Settings = Root.IsValid() ? Root.Find<FOutpostGameComponent>() : nullptr;
        if (Settings == nullptr)
        {
            continue;
        }
        if (Found.IsSet())
        {
            return MakeError("More than one prefab has Outpost Game settings on its root; '{}' is one of them. Keep one.", Entry.SourcePath);
        }
        Found = *Settings;
    }
    if (!Found.IsSet())
    {
        return MakeError("No prefab has Outpost Game settings on its root. Add the component to the root of the game's setup prefab.");
    }
    return Found.GetValue();
}

FTransform FOutpostSetup::FindStart(MWorld& World, const FOutpostGameComponent& Settings)
{
    const MEntity Start = World.Find(Settings.PlayerStartName);
    if (!Start.IsValid())
    {
        FTransform Fallback;
        Fallback.Location = Settings.FallbackStart;
        Fallback.Rotation = FRotator{.Pitch = 0.0f, .Yaw = Settings.FallbackYaw, .Roll = 0.0f}.ToQuat();
        return Fallback;
    }
    const FTransform Placed = Start.ComputeWorldTransform();
    FRotator Heading = Placed.Rotation.ToRotator();
    Heading.Pitch = 0.0f;
    Heading.Roll = 0.0f;
    FTransform Result;
    Result.Location = Placed.Location;
    Result.Rotation = Heading.ToQuat();
    return Result;
}

TResult<MEntity> FOutpostSetup::PlaceRover(MWorld& World, MPrefabLibrary& Prefabs, FAssetId Rover, const FTransform& Start, float Lift)
{
    TResult<MEntity> Placed = Prefabs.Instantiate(World, Rover);
    if (Placed.IsError())
    {
        return Placed.GetError();
    }
    FTransformComponent& Transform = Placed.GetValue().FindOrAdd<FTransformComponent>();
    Transform.Local.Location = Start.Location + FVector::Up() * Lift;
    Transform.Local.Rotation = Start.Rotation;
    return Placed;
}

TResult<MEntity> FOutpostSetup::PlaceCamera(MWorld& World, MPrefabLibrary& Prefabs, FAssetId Camera)
{
    // The scene's camera, found before the new one joins, sets how the picture is exposed
    const MEntity SceneCamera = World.FindViewCamera();
    TResult<MEntity> Placed = Prefabs.Instantiate(World, Camera);
    if (Placed.IsError())
    {
        return Placed.GetError();
    }
    FCameraComponent& Lens = Placed.GetValue().FindOrAdd<FCameraComponent>();
    (void)Placed.GetValue().FindOrAdd<FTransformComponent>();
    if (SceneCamera.IsValid())
    {
        // The scene's lens, with the prefab's exposure, which is tuned for the sunlit ground the rover drives on
        const FCameraComponent& Scene = SceneCamera.Get<FCameraComponent>();
        Lens.Priority = FMath::Max(Lens.Priority, Scene.Priority + 1);
        Lens.bActive = true;
        Lens.Projection = ECameraProjection::Perspective;
        Lens.FieldOfView = Scene.FieldOfView;
        Lens.NearClip = Scene.NearClip;
        Lens.Exposure.Tonemapper = Scene.Exposure.Tonemapper;
        Placed.GetValue().Get<FTransformComponent>().Local = SceneCamera.ComputeWorldTransform();
    }
    return Placed;
}

TResult<int32> FOutpostSetup::DropCrates(MWorld& World, MPrefabLibrary& Prefabs, const FOutpostGameComponent& Settings, int32 Count)
{
    // Layers of rows and columns, each crate turned a little differently, so the pile falls apart as it lands
    const int32 PerRow = FMath::Max(Settings.CratesPerRow, 1);
    const int32 PerLayer = PerRow * PerRow;
    const float Half = static_cast<float>(PerRow - 1) * 0.5f;
    const int32 Total = FMath::Clamp(Count, 0, Settings.MaxCrates);
    for (int32 Index = 0; Index < Total; ++Index)
    {
        TResult<MEntity> Placed = Prefabs.Instantiate(World, Settings.Crate);
        if (Placed.IsError())
        {
            return Placed.GetError();
        }
        const int32 Layer = Index / PerLayer;
        const int32 Row = (Index % PerLayer) / PerRow;
        const int32 Column = Index % PerRow;
        FTransformComponent& Transform = Placed.GetValue().FindOrAdd<FTransformComponent>();
        Transform.Local.Location = Settings.CrateDropCenter + FVector{(static_cast<float>(Column) - Half) * Settings.CrateDropSpacing, (static_cast<float>(Row) - Half) * Settings.CrateDropSpacing, (static_cast<float>(Layer) + 1.0f) * Settings.CrateDropSpacing};
        Transform.Local.Rotation = FRotator{.Pitch = 0.0f, .Yaw = static_cast<float>((Index * 37) % 90), .Roll = 0.0f}.ToQuat();
    }
    return Total;
}

TArray<FVector> FOutpostSetup::ReadRoute(MPrefabLibrary& Prefabs, FAssetId Route)
{
    const MEntity Root = Prefabs.FindPath(Route, "");
    if (!Root.IsValid())
    {
        return {};
    }
    TArray<MEntity> Waypoints = Root.GetChildren();
    Waypoints.StableSort([](MEntity A, MEntity B)
        { return A.GetName() < B.GetName(); });
    TArray<FVector> Locations;
    for (const MEntity Waypoint : Waypoints)
    {
        Locations.Add(Waypoint.ComputeWorldTransform().Location);
    }
    return Locations;
}
