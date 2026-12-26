#pragma once

#include "Core/CoreMinimal.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

// Debug drawing: shapes that code asks for in categories people switch on and off
class SDebugDrawSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the session subsystem, which every world runs in the PrePhysics group */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Adds the categories the session's registry holds, then shows what FWorldDebugSettings names */
    void Initialize(class MSession& Session) override;

    /** Shows again what FWorldDebugSettings names after one of its settings changed */
    void OnSettingsChanged(const struct FStructInfo& Struct) override;

    /** Forgets the shapes whose time ran out and counts down the others */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Adds a category; one with the same name stays as it is, and the first mode added starts on */
    void AddCategory(const FDebugCategory& Category);

    /** Adds every category of Registered as AddCategory does, each in its order */
    void AddCategories(const class MDebugCategoryRegistry& Registered);

    /** Every category, in the order they were added */
    [[nodiscard]] const TArray<FDebugCategory>& GetCategories() const { return Categories; }

    /** The category named Name, or null */
    [[nodiscard]] const FDebugCategory* FindCategory(FStringView Name) const;

    /** True when the category Name is on */
    [[nodiscard]] bool IsShown(FStringView Name) const;

    /** Switches the category Name on or off; a mode switches the previous mode off */
    void SetShown(FStringView Name, bool bShown);

    /** The name of the mode that is on, in lowercase; empty while no mode was added */
    [[nodiscard]] FStringView GetMode() const { return Mode; }

    /** Switches every category that is not a view mode on or off; the mode stays */
    void SetAllShown(bool bShown);

    /** The names of the categories that are on, apart from the mode, joined by commas, sorted */
    [[nodiscard]] FString GetShownList() const;

    /** Switches on exactly the categories in the comma-separated List; the mode stays as it is */
    void SetShownList(FStringView List);

    /** A line from From to To, when Category is on, for Seconds of game time or until the next step */
    void Line(FStringView Category, FVector From, FVector To, float Seconds = 0.0f);

    /** Draws a 3D line from From to To, Thickness pixels wide, while Category is on */
    void Line3D(FStringView Category, FVector From, FVector To, float Seconds = 0.0f, float Thickness = 1.0f, bool bOnTop = false);

    /** Draws a 3D square of Size pixels at At while Category is on */
    void Point3D(FStringView Category, FVector At, float Seconds = 0.0f, float Size = 6.0f, bool bOnTop = false);

    /** A circle of Radius around Center, when Category is on, for Seconds of game time */
    void Circle(FStringView Category, FVector Center, float Radius, float Seconds = 0.0f);

    /** Draws a box of Size around Center facing Rotation while Category is on */
    void Box(FStringView Category, FVector Center, FVector2 Size, FQuat Rotation, float Seconds = 0.0f);

    /** Words centered on At, when Category is on, for Seconds of game time or until the next step */
    void Text(FStringView Category, FVector At, FStringView Words, float Seconds = 0.0f);

    /** The shapes of this step */
    [[nodiscard]] TArrayView<const FDebugShape> GetShapes() const { return Shapes; }

private:
    /** Keeps Shape, in Category's color, when Category is on */
    void AddShape(FStringView Category, FDebugShape Shape);

    /** Shows the categories that the session's FWorldDebugSettings names */
    void ApplySettings();

private:
    /** The session's settings; null without settings or before Initialize */
    const class MSettingRegistry* Settings = nullptr;

    /** Every category */
    TArray<FDebugCategory> Categories;

    /** The name of the mode that is on, in lowercase */
    FString Mode;

    /** The names of the categories that are on, apart from the mode */
    TArray<FString> Shown;

    /** This step's shapes */
    TArray<FDebugShape> Shapes;
};
