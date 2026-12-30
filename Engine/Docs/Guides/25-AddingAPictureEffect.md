# 25. Adding a Picture Effect

**Guide 25 of 26** · Previous: [Extending the Editor](24-ExtendingTheEditor.md) · Next: [Making It Fast](26-MakingItFast.md)

In this guide, you show the island as an old map, drawn with ink on yellow paper.

The engine draws the whole scene first. Then a **post process** can change the finished picture. It is a **shader**, a small program that the graphics card runs for each pixel. Shaders in moon are written in the language Slang.

## Before you start

- Have a 3D project with C++ code and a camera with perspective, such as Island after [guide 14](14-WalkingAround.md).

## 1. Write the shader

1. Make a folder called `Shaders` in `Source/Island`, beside `Private`.
2. Make `OldMap.slang` in it:

```slang
// The picture as an old map: ink where the distance jumps, on yellow paper
import PostProcess;

struct FOldMap
{
    float3 Paper;
    float Strength;
    float InkWidth;
};

[[vk::push_constant]]
ConstantBuffer<FPostProcessConstants<FOldMap>> Constants;

[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// How much ink is at a place: 1 where something nearer ends in front of something farther
float FindInk(float2 Place)
{
    const float2 Step = Constants.Own.InkWidth / Constants.Input.Size;
    const float Here = ReadDepth(Constants.Input, Place);
    const float Sides = ReadDepth(Constants.Input, Place + float2(Step.x, 0.0)) + ReadDepth(Constants.Input, Place - float2(Step.x, 0.0));
    const float Ends = ReadDepth(Constants.Input, Place + float2(0.0, Step.y)) + ReadDepth(Constants.Input, Place - float2(0.0, Step.y));
    const float Jump = abs(Sides - 2.0 * Here) + abs(Ends - 2.0 * Here);
    return smoothstep(0.05, 0.15, Jump / max(Here, 1e-6));
}

[shader("fragment")]
float4 FragmentMain(FScreenOutput Input) : SV_Target
{
    const float4 Picture = ReadPicture(Constants.Input, Input.TextureCoordinate);

    // Three shades of paper take the place of the colors
    const float Light = dot(Picture.rgb, float3(0.3, 0.6, 0.1));
    const float Shade = 0.7 + 0.15 * floor(saturate(Light) * 2.99);
    const float3 Ink = float3(0.2, 0.12, 0.06);
    const float3 Map = lerp(Constants.Own.Paper * Shade, Ink, FindInk(Input.TextureCoordinate));
    return float4(lerp(Picture.rgb, Map * Picture.a, Constants.Own.Strength), Picture.a);
}
```

`FragmentMain` gives the color of one pixel:

- `ReadPicture` is the picture that the engine drew.
- `ReadDepth` tells how near the thing at a pixel is. On a flat surface, it changes evenly. Where one thing ends in front of another, it jumps. `FindInk` compares a pixel with its four neighbors, and draws a line at the jump.
- `Constants.Own` has the values that the game sends.

## 2. Give it values

The values go in a component on the camera. So each camera can have its own look, and the Editor shows the values.

1. Make the folder `OldMap/Components` in `Source/Island/Private/Island`.
2. Make `COldMapComponent.h` in it:

```cpp
#pragma once

#include "Core/CoreMinimal.h"

// On a camera: shows the world as an old map, drawn with ink on paper
struct COldMapComponent final
{
    /** How much of the map shows: 0 is the plain picture, 1 is only the map */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), ClampMax(1.0f))
    float Strength = 1.0f;

    /** How wide the lines of ink are, in pixels */
    MPROPERTY(EditAnywhere, ClampMin(0.5f), ClampMax(6.0f))
    float InkWidth = 1.5f;

    /** The color of the paper */
    MPROPERTY(EditAnywhere)
    FColor Paper = FColor(236, 214, 168);
};
```

## 3. Connect the two

1. Make the folder `OldMap/Libraries` beside it, and the file `LOldMapLibrary.h` in it:

```cpp
#pragma once

// The post process that draws the world as an old map
class LOldMapLibrary final
{
public: // Functions
    LOldMapLibrary() = delete;

    /** Adds it to the engine's post processes */
    static void Register(class MPostProcessRegistry& PostProcesses);
};
```

2. Make `LOldMapLibrary.cpp` beside it:

```cpp
#include "Island/OldMap/Libraries/LOldMapLibrary.h"

#include "Core/Math/Types/FVector.h"
#include "Island/OldMap/Components/COldMapComponent.h"
#include "Rendering/Libraries/LShaderLayoutLibrary.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
#include "Shaders/OldMap.layout.h"
#include "Shaders/OldMap.spv.h"
#include "World/Objects/MWorld.h"

// The same values as FOldMap in OldMap.slang, in the same order
struct FOldMap final
{
    FVector Paper;
    float Strength = 1.0f;
    float InkWidth = 1.5f;
};
static_assert(LShaderLayoutLibrary::Matches<FOldMap>(OldMapLayout, "FOldMap"));

void LOldMapLibrary::Register(MPostProcessRegistry& PostProcesses)
{
    FPostProcessDesc Map;
    Map.Name = "island.old_map";
    Map.Label = "Old Map";
    Map.Shader = "OldMap";
    Map.Spirv = OldMapSpirv;
    Map.bReadsDepth = true;
    Map.Gather = [](MWorld&, FEntity Camera, FPostProcessParameters& Out)
    {
        const COldMapComponent* const Look = Camera.FindComponent<COldMapComponent>();
        if (Look == nullptr || Look->Strength <= 0.0f)
        {
            return false;
        }
        FOldMap Parameters;
        Parameters.Paper = FVector(Look->Paper.R, Look->Paper.G, Look->Paper.B) / 255.0f;
        Parameters.Strength = Look->Strength;
        Parameters.InkWidth = Look->InkWidth;
        Out.Set(Parameters);
        return true;
    };
    PostProcesses.Register(MoveTemp(Map));
}
```

`Gather` runs once in each frame. It looks for your component on the camera, and copies its values to the shader. When it returns false, the effect costs nothing. The build makes the two files in `Shaders/` from your shader, and `static_assert` stops the build when the two structs differ.

3. Register the effect in `MIslandModule.cpp`. Add two includes, and one line in `Register`:

```cpp
#include "Island/OldMap/Libraries/LOldMapLibrary.h"
#include "Rendering/Registries/MPostProcessRegistry.h"
```

```cpp
LOldMapLibrary::Register(Registries.GetRegistry<MPostProcessRegistry>());
```

If `Register` has no lines yet, its parameter is `MRegistries& /*Registries*/`. Take the two comment marks away.

4. Save the scene, then press `Ctrl Alt R`.

## 4. Look at it

1. Select the camera of your player. In the Outliner, it can be below the player: click the arrow to see it.
2. Click **Add Component** and select **Old Map**.
3. Press `Alt P`.

![The island as an old map: brown lines of ink on yellow paper](Images/Guide-OldMap.png)

The effect shows while the game plays. The Editor's own view stays as it is, so you can still work in it.

4. While the game plays, press `Shift F1` to free the mouse. Click the camera in the Outliner, and drag **Strength** and **Ink Width** in Details. The picture changes at once.
5. Press `Esc`, and click **Keep** in the notice to keep your values.

## 5. Change the shader

1. Change `0.7 + 0.15` in `OldMap.slang` to `0.4 + 0.3`. The shades are now farther apart.
2. Press `Ctrl S`, then `Ctrl Alt R`, and play.

A mistake in the shader stops the build, and the **Output Log** shows the line. The Editor that is open stays open.

> [!TIP]
> A change of the shader needs a build, but a change of a value does not. So make a value of each number that you want to try out.

## Result

Your game has a look that no other game has. [Inside the Renderer](../Technical/Renderer.md#add-a-post-process-from-a-module) lists all that a post process can read, such as the place of a pixel in the world.

## Next

[Guide 26: Making It Fast](26-MakingItFast.md)
