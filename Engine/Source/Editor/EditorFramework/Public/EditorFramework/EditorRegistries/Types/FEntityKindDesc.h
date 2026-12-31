#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Style/Types/FUIIcon.h"
#include "UI/Types/FUIStyle.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Types/FEntity.h"

// What the lines of a selected entity are drawn with, in one view
struct FEntityLines final
{
    FEntityLines(TArray<FDebugShape>& InLines, const FDebugShape& InStyle, float InPixelSize, float InThin)
        : Lines(InLines), Style(InStyle), PixelSize(InPixelSize), Thin(InThin)
    {
    }

    /** The lines so far */
    TArray<FDebugShape>& Lines;

    /** What each line starts as: its color and its usual thickness */
    FDebugShape Style;

    /** How many centimeters a pixel covers where the entity is, for lines that stay as long at any distance */
    float PixelSize = 0.0f;

    /** The thickness of a thin line */
    float Thin = 1.0f;

    /** Adds a line of the world, thin for what matters less */
    void AddLine(const FVector& From, const FVector& To, bool bThin = false) const
    {
        FDebugShape& Line = Lines.Emplace(Style);
        Line.From = From;
        Line.To = To;
        Line.Thickness = bThin ? Thin : Style.Thickness;
    }
};

// How Place Here in the viewport makes a new entity of a kind
struct FEntityPlacing final
{
    /** An entity named InName that the menu offers as InLabel, in the submenu InGroup or without one */
    FEntityPlacing(FStringView InLabel, FStringView InGroup, FStringView InName, const FQuat& InRotation = FQuat::Identity())
        : Label(InLabel), Group(InGroup), Name(InName), Rotation(InRotation)
    {
    }

    /** Its label in the menu, and the submenu it is in; empty for the menu itself */
    FString Label;
    FString Group;

    /** The name and the rotation of the new entity */
    FString Name;
    FQuat Rotation = FQuat::Identity();
};

// What the editor shows of the entities with one component, such as lights: their type in lists, their mark and their lines in the viewport
struct FEntityKindDesc final
{
    /** The component, by its name in scene files */
    FName Component;

    /** Whether Entity has the component */
    bool (*IsOn)(FEntity Entity) = nullptr;

    /** What such an entity is, as the Type column of the Outliner says it. Several kinds may share a name, such as all lights */
    FString Name;

    /** The icon and its color, one of the colors of the style */
    FUIIcon Icon = EUIIcon::Box;
    FColor FUIColors::* Color = &FUIColors::EntityOther;

    /** An entity with several of these components is what the lowest number says */
    int32 Order = 100;

    /** True when the entity shows something of its own in the scene, so it needs no mark */
    bool bShows = false;

    /** False when the mouse over the entity draws no edge around it, such as around a whole terrain */
    bool bOutlinesHover = true;

    /** Paints the round badge that marks the entity, with LBadgesLibrary. Null for a small dot */
    TFunction<void(struct FImage& Image)> PaintBadge{};

    /** Adds what the entity draws while it is selected, such as where a camera looks; may be null */
    TFunction<void(FEntity Entity, const FTransform& World, const FEntityLines& Out)> AddLines{};

    /** How to place a new one from the menu of the viewport; unset to leave it out */
    TOptional<FEntityPlacing> Placing;

    /** The kind of the entities with ComponentType, which are a InName */
    template <typename ComponentType>
    [[nodiscard]] static FEntityKindDesc Of(FStringView InName, int32 InOrder)
    {
        FEntityKindDesc Desc;
        Desc.Component = FName::FromRuntime(LReflectionLibrary::GetStruct<ComponentType>().Name);
        Desc.IsOn = [](FEntity Entity)
        {
            return Entity.HasComponent<ComponentType>();
        };
        Desc.Name = FString(InName);
        Desc.Order = InOrder;
        return Desc;
    }
};
