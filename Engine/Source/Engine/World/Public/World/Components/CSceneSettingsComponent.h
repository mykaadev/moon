#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/ComponentsTypes.h"
#include "World/Types/FSceneValue.h"

// A scene's settings, held by one entity: 2D plane, gravity, background color, values for materials and notes
struct MSTRUCT(DisplayName("World Settings")) CSceneSettingsComponent final
{
    /** True for a 2D scene: all of it happens on its plane */
    MPROPERTY(EditAnywhere, DisplayName("2D Scene"),
        Tooltip("Everything happens on the plane below: effects stay on it, hit 2D bodies and are drawn among the sprites. Off for a 3D scene"))
    bool bFlat = false;

    /** The 2D plane: the editor looks at it from above or from the front */
    MPROPERTY(EditAnywhere, Tooltip("The scene's 2D plane: top-down on XY, or a side view on YZ"))
    EScenePlane Plane = EScenePlane::TopDown;

    /** What pulls everything that falls, in centimeters per second squared */
    MPROPERTY(EditAnywhere, Units("cm/s\xC2\xB2"), Tooltip("Pulls bodies, characters, cloth and particles, in cm/s\xC2\xB2: (0, 0, -980) on Earth, (0, 0, -162) on the Moon, zero in space. 2D bodies fall along the plane of the scene, so they do not fall when it is seen from above"))
    FVector Gravity = FVector(0.0f, 0.0f, -980.0f);

    /** The color where nothing is drawn */
    MPROPERTY(EditAnywhere, Tooltip("The color behind everything, where nothing is drawn. A Sky covers it"))
    FColor Background = FColor::FromHex(0x111317);

    /** What all materials of the scene can read. Code changes them with LSceneValuesLibrary */
    MPROPERTY(EditAnywhere, DisplayName("Scene Values"), Tooltip("Values that all materials of the scene can read, each with a Scene Value node of the same name"))
    TArray<FSceneValue> Values;

    /** How sprites of the same draw order are ordered */
    MPROPERTY(EditAnywhere, Advanced, Category("Rendering"), Tooltip("Sprites of the same draw order: by texture, so they draw together, or lower on the screen on top"))
    ESpriteSort SpriteSort = ESpriteSort::DrawOrder;

    /** How far in centimeters the camera may go from the world origin before the origin moves */
    MPROPERTY(EditAnywhere, Advanced, Units("cm"), Category("Large Worlds"), ClampMin(0), Tooltip("When the view camera goes this far from the origin, in centimeters, the origin moves to it, so locations stay precise; 0 never moves it"))
    float OriginShiftDistance = 0.0f;

    /** Notes about the scene */
    MPROPERTY(EditAnywhere, Tooltip("Notes about the scene, for people"))
    FString Notes;
};
