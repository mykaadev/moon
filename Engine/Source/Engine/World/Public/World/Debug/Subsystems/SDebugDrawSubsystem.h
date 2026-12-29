#pragma once

#include "Core/CoreMinimal.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

// Keeps the shapes that LDrawDebugLibrary draws, and the categories that people switch on and off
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

    /** Keeps Shape for as long as it says; never in Shipping. LDrawDebugLibrary makes the shapes */
    void AddShape(FDebugShape Shape);

    /** The shapes of this step */
    [[nodiscard]] TArrayView<const FDebugShape> GetShapes() const { return Shapes; }

private:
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
