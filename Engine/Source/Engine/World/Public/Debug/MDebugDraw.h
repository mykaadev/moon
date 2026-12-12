#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "World/MWorld.h"

// Debug drawing: shapes that gameplay and the engine ask for, in categories that people switch
// on and off. A shape in a category that is off is never kept, so code can draw freely. Shapes
// last until the next fixed step begins, so a frame without a step still shows them, or for the
// Seconds given, counted in game time, so a paused game keeps them. The session makes one, which
// starts with the categories the modules registered, so every world finds it. In Shipping builds
// it keeps no shapes, and the session gives it no categories:
//
//     if (MDebugDraw* const Debug = World.FindSubsystem<MDebugDraw>())
//     {
//         Debug->Line("ai.paths", From, To);
//         Debug->Text("ai.paths", Guard, "chasing", 2.0f);
//     }
class MDebugDraw final : public MSubsystem
{
public: // Functions
    /** Registers the session subsystem, which every world runs in the PrePhysics group */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Adds the categories the session's registry holds, then shows what FWorldDebugSettings names */
    void Initialize(class MSession& Session) override;

    /** Shows again what FWorldDebugSettings names after one of its settings changed */
    void OnSettingsChanged(const struct FStructInfo& Struct) override;

    /** Forgets the shapes whose time ran out and counts down the others; it runs at the start of each fixed step */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Adds a category; one with the same name already there stays as it is. The first mode added is on until another is chosen */
    void AddCategory(const FDebugCategory& Category);

    /** Adds every category of Registered as AddCategory does: the modes, then the others, each in their order */
    void AddCategories(const class MDebugCategories& Registered);

    /** Every category, in the order they were added */
    [[nodiscard]] const TArray<FDebugCategory>& GetCategories() const { return Categories; }

    /** The category named Name, or null */
    [[nodiscard]] const FDebugCategory* FindCategory(FStringView Name) const;

    /** True when the category Name is on */
    [[nodiscard]] bool IsShown(FStringView Name) const;

    /** Switches the category Name on or off; for a mode, on switches the previous mode off and off goes back to the first. Unknown names are kept for later categories */
    void SetShown(FStringView Name, bool bShown);

    /** The name of the mode that is on, in lowercase; empty while no mode was added */
    [[nodiscard]] FStringView GetMode() const { return Mode; }

    /** Switches every category that is not a view mode on or off; the mode stays */
    void SetAllShown(bool bShown);

    /** The names of the categories that are on, apart from the mode, joined by commas, sorted */
    [[nodiscard]] FString GetShownList() const;

    /** Switches on exactly the categories that List names, separated by commas; the mode stays as it is, and modes in List are left out */
    void SetShownList(FStringView List);

    /** A line from From to To, when Category is on, for Seconds of game time or until the next step */
    void Line(FStringView Category, FVector From, FVector To, float Seconds = 0.0f);

    /** A 3D line from From to To, Thickness pixels wide, while Category is on, for Seconds of game time or one step; bOnTop shows it through surfaces */
    void Line3D(FStringView Category, FVector From, FVector To, float Seconds = 0.0f, float Thickness = 1.0f, bool bOnTop = false);

    /** A 3D square of Size pixels at At, while Category is on, for Seconds of game time or one step; bOnTop shows it through surfaces */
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
    void AddShape(FStringView Category, FDebugShape Shape);

    /** Shows the categories that the session's FWorldDebugSettings names, when the session has settings */
    void ApplySettings();

private:
    /** The session's settings, which hold FWorldDebugSettings; null without settings or before Initialize */
    const class MSettings* Settings = nullptr;

    /** Every category */
    TArray<FDebugCategory> Categories;

    /** The name of the mode that is on, in lowercase */
    FString Mode;

    /** The names of the categories that are on, apart from the mode */
    TArray<FString> Shown;

    /** This step's shapes */
    TArray<FDebugShape> Shapes;
};
