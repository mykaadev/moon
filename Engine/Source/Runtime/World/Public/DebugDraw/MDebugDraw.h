#pragma once

#include "CoreMinimal.h"
#include "DebugDraw/DebugDrawTypes.h"
#include "World/MWorld.h"

// Debug drawing: shapes that gameplay and the engine ask for, in categories that people switch
// on and off. A shape in a category that is off is never kept, so code can draw freely. Shapes
// last until the next fixed step begins, so a frame without a step still shows them. The engine
// has the physics' categories; a game adds its own. The application adds one to its session
// outside Shipping builds, so every world finds it:
//
//     if (MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>())
//     {
//         Debug->Line("ai.paths", From, To);
//     }
class MDebugDraw final : public MSubsystem
{
public: // Functions
    /** Debug drawing with the engine's categories, all of them off */
    MDebugDraw();

    /** Forgets the last step's shapes; it runs at the start of each fixed step */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Adds a category; one with the same name already there stays as it is */
    void AddCategory(const FDebugCategory& Category);

    /** Every category, in the order they were added */
    [[nodiscard]] const TArray<FDebugCategory>& GetCategories() const { return Categories; }

    /** The category named Name, or null */
    [[nodiscard]] const FDebugCategory* FindCategory(FStringView Name) const;

    /** True when the category Name is on */
    [[nodiscard]] bool IsShown(FStringView Name) const;

    /** Switches the category Name on or off; a name that no category has yet is kept, for a category that comes later */
    void SetShown(FStringView Name, bool bShown);

    /** The names of the categories that are on, joined by commas, sorted */
    [[nodiscard]] FString GetShownList() const;

    /** Switches on exactly the categories that List names, separated by commas */
    void SetShownList(FStringView List);

    /** A line from From to To, when Category is on */
    void Line(FStringView Category, FVector From, FVector To);

    /** A circle of Radius around Center, when Category is on */
    void Circle(FStringView Category, FVector Center, float Radius);

    /** A box of Size around Center, facing Rotation, when Category is on */
    void Box(FStringView Category, FVector Center, FVector2 Size, FQuat Rotation);

    /** The shapes of this step */
    [[nodiscard]] TArrayView<const FDebugShape> GetShapes() const { return Shapes; }

    /**
     * Adds to Out the shape of each collider of World whose category is on: static colliders,
     * moving bodies and triggers, from their components, where their transforms are blended
     * Alpha of the way from the last step to this one. It reads the components, so it works in
     * a world that never steps, such as an editor's
     */
    void AddColliderShapes(MWorld& World, float Alpha, TArray<FDebugShape>& Out) const;

    /** The engine's categories: static colliders, moving bodies, sensors, contacts and velocities */
    static constexpr FStringView Colliders = "colliders";
    static constexpr FStringView Bodies = "bodies";
    static constexpr FStringView Triggers = "triggers";
    static constexpr FStringView Contacts = "contacts";
    static constexpr FStringView Velocities = "velocities";

private:
    /** Keeps Shape, in Category's color, when Category is on */
    void Add(FStringView Category, FDebugShape Shape);

private: // Variables
    /** Every category */
    TArray<FDebugCategory> Categories;

    /** The names of the categories that are on */
    TArray<FString> Shown;

    /** This step's shapes */
    TArray<FDebugShape> Shapes;
};
