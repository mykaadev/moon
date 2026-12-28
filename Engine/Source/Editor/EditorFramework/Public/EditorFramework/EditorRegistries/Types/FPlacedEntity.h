#pragma once

#include "Core/CoreMinimal.h"

// A value of a component of a new entity
struct FPlacedValue final
{
    /** The property, such as "Sprite.Size" */
    FString Path;

    /** The value as a scene writes it, such as [10.0, 20.0] */
    FString Value;
};

// An entity that an asset puts into the scene when a person drops it there
struct FPlacedEntity final
{
public: // Functions
    /** Adds a component, by its name in scenes, such as "Sprite" */
    void AddComponent(FStringView Component) { Components.Add(FString(Component)); }

    /** Sets the property Path of a component that was added to Value, as a scene writes it */
    void SetValue(FStringView Path, FStringView Value)
    {
        FPlacedValue& Added = Values.Emplace();
        Added.Path = FString(Path);
        Added.Value = FString(Value);
    }

    /** The same for a text or an asset, which scenes write in quotes */
    void SetText(FStringView Path, FStringView Text) { SetValue(Path, FString::Format("\"{}\"", Text)); }

public: // Variables
    /** Its name */
    FString Name;

    /** Its components apart from the transform */
    TArray<FString> Components;

    /** The values of the components that differ from the defaults */
    TArray<FPlacedValue> Values;

    /** How far above its place it goes, in centimeters, such as for a model to stand on the ground with its lowest point */
    float Lift = 0.0f;

    /** The entities under it */
    TArray<FPlacedEntity> Children;
};
