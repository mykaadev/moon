#pragma once

#include "Core/CoreMinimal.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FSceneValue.h"

// The values that all materials of a scene can read, such as how wet the world is. The World Settings hold them
class LSceneValuesLibrary final
{
public: // Functions
    LSceneValuesLibrary() = delete;

    /** Gives the value Name of World's scene a number, a color or a vector. The next picture shows it, so it may change every frame */
    static void Set(MWorld& World, FStringView Name, float Number);
    static void Set(MWorld& World, FStringView Name, FColor Color);
    static void Set(MWorld& World, FStringView Name, const FVector& Vector);

    /** The values of World's scene */
    [[nodiscard]] static TArray<FSceneValue> GetAll(MWorld& World);

private:
    /** The value Name of World's scene as one of Kind, made when it is not there */
    static FSceneValue& FindOrAdd(MWorld& World, FStringView Name, ESceneValueKind Kind);
};
