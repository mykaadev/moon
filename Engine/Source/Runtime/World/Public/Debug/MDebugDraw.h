#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "World/MWorld.h"

// Debug drawing: shapes that gameplay and the engine ask for, in categories that people switch
// on and off. A shape in a category that is off is never kept, so code can draw freely. Shapes
// last until the next fixed step begins, so a frame without a step still shows them, or for the
// Seconds given, counted in game time, so a paused game keeps them. The engine
// has the physics' categories; a game adds its own. The application adds one to its session
// outside Shipping builds, so every world finds it:
//
//     if (MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>())
//     {
//         Debug->Line("ai.paths", From, To);
//         Debug->Text("ai.paths", Guard, "chasing", 2.0f);
//     }
class MDebugDraw final : public MSubsystem
{
public: // Functions
    /** Forgets the shapes whose time ran out and counts down the others; it runs at the start of each fixed step */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Adds a category; one with the same name already there stays as it is */
    void AddCategory(const FDebugCategory& Category);

    /** Every category, in the order they were added */
    [[nodiscard]] const TArray<FDebugCategory>& GetCategories() const { return Categories; }

    /** The category named Name, or null */
    [[nodiscard]] const FDebugCategory* FindCategory(FStringView Name) const;

    /** True when the category Name is on */
    [[nodiscard]] bool IsShown(FStringView Name) const;

    /** Switches the category Name on or off; switching a mode on switches the other modes off. A name that no category has yet is kept, for a category that comes later */
    void SetShown(FStringView Name, bool bShown);

    /** The name of the mode that is on, or DefaultMode when none is */
    [[nodiscard]] FString GetMode() const;

    /** The names of the categories that are on, apart from the mode, joined by commas, sorted */
    [[nodiscard]] FString GetShownList() const;

    /** Switches on exactly the categories that List names, separated by commas; the mode stays as it is, and modes in List are left out */
    void SetShownList(FStringView List);

    /** A line from From to To, when Category is on, for Seconds of game time or until the next step */
    void Line(FStringView Category, FVector From, FVector To, float Seconds = 0.0f);

    /** A line from From to To in the 3D world, Thickness pixels wide, seen through the scene's camera, when Category is on, for Seconds of game time or until the next step. With bOnTop it shows through the scene's surfaces */
    void Line3D(FStringView Category, FVector From, FVector To, float Seconds = 0.0f, float Thickness = 1.0f, bool bOnTop = false);

    /** A square of Size pixels at At in the 3D world, seen through the scene's camera, when Category is on, for Seconds of game time or until the next step. With bOnTop it shows through the scene's surfaces */
    void Point3D(FStringView Category, FVector At, float Seconds = 0.0f, float Size = 6.0f, bool bOnTop = false);

    /** A circle of Radius around Center, when Category is on, for Seconds of game time or until the next step */
    void Circle(FStringView Category, FVector Center, float Radius, float Seconds = 0.0f);

    /** A box of Size around Center, facing Rotation, when Category is on, for Seconds of game time or until the next step */
    void Box(FStringView Category, FVector Center, FVector2 Size, FQuat Rotation, float Seconds = 0.0f);

    /** Words centered on At, when Category is on, for Seconds of game time or until the next step */
    void Text(FStringView Category, FVector At, FStringView Words, float Seconds = 0.0f);

    /** The shapes of this step */
    [[nodiscard]] TArrayView<const FDebugShape> GetShapes() const { return Shapes; }

private:
    /** Keeps Shape, in Category's color, when Category is on */
    void Add(FStringView Category, FDebugShape Shape);

    /** True when Name is a mode's category */
    [[nodiscard]] bool IsMode(FStringView Name) const;

public: // Variables
    /** The mode that draws the view as it normally looks, which GetMode gives while no mode is on */
    static constexpr FStringView DefaultMode = "lit";

private:
    /** Every category */
    TArray<FDebugCategory> Categories;

    /** The names of the categories that are on */
    TArray<FString> Shown;

    /** This step's shapes */
    TArray<FDebugShape> Shapes;
};
