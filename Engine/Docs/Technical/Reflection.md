# Properties

A property is a variable that the engine knows. You write `MPROPERTY` before a variable, and the editor shows it, scenes save it and prefabs can override it. A variable without `MPROPERTY` is private to your code.

## Add a property

Write `MPROPERTY` on the line before a variable of a component or a behavior:

```cpp
class BDoorBehavior final : public BBehavior
{
public: // Variables
    /** How fast the door opens, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Motion"), ClampMin(0.0f), Units("cm/s"))
    float Speed = 200.0f;

private: // Variables
    /** Seconds since the door opened: your code only */
    float OpenTime = 0.0f;
};
```

Build the project. The **Details** panel now shows **Speed**, in the group **Motion**. The editor makes the name from the variable: `OpenDelay` shows as **Open Delay**, and `bLocked` shows as **Locked**.

The build registers the component or the behavior by itself. [World](World.md) says which types it finds.

The value in your code, `200.0f`, is the default. A scene saves only the values that are different from the default. If you change the default in code, each entity that did not change the value gets the new default.

## Common tasks

### Choose what the editor shows and what the scene saves

| You write | The editor | The scene |
| --- | --- | --- |
| `MPROPERTY(EditAnywhere)` | Shows it. You can change it | Saves it |
| `MPROPERTY(VisibleAnywhere)` | Shows it. You cannot change it | Saves it |
| `MPROPERTY()` | Does not show it | Saves it |
| `MPROPERTY(VisibleAnywhere, Transient)` | Shows it. You cannot change it | Does not save it |
| no `MPROPERTY` | Does not show it | Does not save it |

Use the fourth one to see a value change while the game runs.

### Show a property only when it applies

```cpp
MPROPERTY(EditAnywhere)
bool bHasShadow = false;

MPROPERTY(EditAnywhere, EditCondition("bHasShadow"))
float ShadowSize = 50.0f;
```

Other conditions are `"!bHasShadow"` for false, and `"Shape == Box | Sphere"` for an enum with one of these values. The condition can read only a property of the same struct.

### Select an asset

```cpp
#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"

MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture))
FAssetId Icon;
```

The editor offers only textures. Each module that owns a type of asset keeps its name as a constant, such as `FAssetsAssetTypes::Mesh`, `FWorldAssetTypes::Prefab` or `FGameUIAssetTypes::Widget`. A type that no linked module registers stops the program at the start. Refer to [Assets](Assets.md).

`TAssetRef<ASoundAsset>` does the same for a sound, without `AssetType`.

### Select another entity

```cpp
#include "World/Types/FEntityRef.h"
#include "World/Types/TBehaviorRef.h"

MPROPERTY(EditAnywhere)
FEntityRef Target;

MPROPERTY(EditAnywhere)
TBehaviorRef<MLauncher> Launcher;
```

Get the entity with `Target.Resolve(GetWorld())`, and the behavior with `Launcher.Resolve(GetWorld())`.

### Select one of some values

Use an enum. It needs no marker:

```cpp
enum class ERockSize : uint8
{
    Small,
    Medium,
    Large,
    Count,
};

MPROPERTY(EditAnywhere)
ERockSize Size = ERockSize::Small;
```

The editor does not show a value with the name `Count`, so you can use it as the number of values.

### Group values in a struct

A struct can be a property when it has properties of its own:

```cpp
struct FLandingLeg final
{
    MPROPERTY(EditAnywhere, Units("cm"))
    float Length = 80.0f;

    MPROPERTY(EditAnywhere)
    FColor Color = FColor::White();
};
```

```cpp
MPROPERTY(EditAnywhere)
TArray<FLandingLeg> Legs;
```

### Hold a value of any type of a kind

Sometimes each element of a list needs its own values: an item heals, plays a sound or gives warmth. Make a **kind**: a struct marked with `Kind`, and a type for each thing that a value can be.

```cpp
struct MSTRUCT(Kind, DisplayName("Item Effect")) FItemEffect
{
};

struct MSTRUCT(DisplayName("Heal"), Category("Body"), Tooltip("Gives health back")) FHealEffect final : public FItemEffect
{
    MPROPERTY(EditAnywhere, ClampMin(1))
    int32 Amount = 10;
};
```

The build finds each struct in your headers that derives from the kind, and registers it. Another module can add types to the same kind in the same way. A struct with a pure virtual function is only a base, so nobody can select it. Files hold the name of the struct without its `F`, here `HealEffect`.

A property holds one value of the kind, or a list of them:

```cpp
#include "Core/Reflection/Types/TAnyOf.h"

MPROPERTY(EditAnywhere)
TAnyOf<FItemEffect> OnUse;

MPROPERTY(EditAnywhere)
TArray<TAnyOf<FItemEffect>> OnEat;
```

The editor shows a field to select the type, and the properties of that type below it. When you select a different type, the properties that both types have keep their values. The **+** of a list asks for the type first. Right-click an element to duplicate it, or to copy it to another list of the same kind.

Your code asks for a type:

```cpp
if (const FHealEffect* const Heal = OnUse.Find<FHealEffect>())
{
    Health += Heal->Amount;
}
```

| Function | Result |
| --- | --- |
| `Find<FHealEffect>()` | The value, or null when it is of another type or empty |
| `Get()` | The value as the struct of the kind, or null. Use it when that struct has virtual functions |
| `IsSet()` | False when it is empty |
| `OnUse = FHealEffect()`, `Set<FHealEffect>()` | Holds a value of that type |
| `Reset()` | Holds nothing |

A copy has a value of its own. A type of the kind can hold values of the same kind, for example an effect that runs other effects. `Projects/Sandbox` has an example in `SandboxItemEffects.h` and in the item `Items/Crystal`.

Each value is a block of memory of its own. When code reads thousands of them each frame, copy what it needs into an array when the game starts.

### Give a type a different name in the editor

```cpp
struct MSTRUCT(DisplayName("Autopilot Route")) CAutopilotRouteComponent final
```

Without `MSTRUCT`, the editor leaves out the letter and the ending that say the kind of the type: `CAutopilotRouteComponent` shows as **Autopilot Route**.

### Keep a value in range

`ClampMin` and `ClampMax` work in the editor and for [settings](SettingsAndConsole.md#add-your-own-setting). A scene file or your code can still set a different value. To be sure, or to calculate one value from others, override `OnValidate` in a behavior:

```cpp
void BDoorBehavior::OnValidate()
{
    Speed = LMathLibrary::Max(Speed, 0.0f);
}
```

The engine calls it each time that a scene, a prefab or the editor sets the properties.

## Rename safely

Files contain the names of your properties and types. When you change a name in code, old files do not match.

| You rename | Do this |
| --- | --- |
| A property | Add `Redirect` with the old name |
| A component or a behavior | Replace the old name in the files of `Content/` |
| An enum value | Replace the old name in the files of `Content/` |
| A type of a kind | Add `Redirect` with the old name: `struct MSTRUCT(Redirect("HealEffect")) FMendEffect` |

`Redirect` reads the old name, and the next save writes the new name:

```cpp
MPROPERTY(EditAnywhere, Redirect("Speed"))
float OpenSpeed = 200.0f;
```

Keep it until you save all scenes and prefabs again.

For a type, look for its table. If you rename `BDoorBehavior` to `BGateBehavior`, replace `.Door]` with `.Gate]` in the object files. Close the editor first, and look at the changes in version control before you open it again.

If you forget, this is the result:

| Old name in a file | Result |
| --- | --- |
| A property | A warning. The property gets its default |
| A component or a behavior | A warning. The entity loads without it |
| An enum value | An error. The scene does not load |
| A type of a kind, or a property or enum value in one | A warning. The value has no effect, but the file keeps its text |

**Caution:** do not save a scene that gave a warning for a property, a component or a behavior. The save removes the old values from the file.

A value of a kind is safer: a save writes the text back as it was. This also helps when a plugin is off for a time. **Problems** lists such a value, and Details shows its text until you select a type. One case is not safe: a property that is gone from a struct in a list inside such a value.

## Reference

### Specifiers

| Specifier | Use it on | Effect |
| --- | --- | --- |
| `EditAnywhere` | All | The editor shows the property and can change it |
| `VisibleAnywhere` | All | The editor shows the property |
| `Transient` | All | The engine never saves the property |
| `SaveGame` | All | Only [save games](SaveGames.md) save the property. Scenes do not |
| `Category("Name")` | All | The group in the editor |
| `DisplayName("Name")` | All, and types | The name in the editor |
| `Tooltip("Text")` | All | The help text in the editor. Without it, the editor shows the `/** */` comment above the property |
| `Advanced` | All | The editor hides the property under a **More** row while it has its default |
| `EditCondition("Text")` | All | Shows the property only when another property has a value |
| `Redirect("OldName")` | All | Reads the old name of a property from files |
| `ClampMin(0.0f)` | Numbers | The smallest value that the editor and a setting accept |
| `ClampMax(1.0f)` | Numbers | The largest value that the editor and a setting accept |
| `Units("cm")` | Numbers | The unit that the editor shows. It does not convert the value |
| `AssetType(FAssetsAssetTypes::Texture)` | `FAssetId` | The type of asset that you can select |
| `MeshPartOf("Mesh")` | `FString` | Offers the parts of the mesh that the property `Mesh` selects |
| `Options("EntityProperties")` | `FString` | Offers a list to pick from. Refer to [Editor](Editor.md#offer-a-list-to-pick-from) for the lists of the engine and your own |
| `Suggestions("InputActions")` | `FString` | Offers a list to pick from, and also takes a text that is not in the list. The lists are the ones of `Options` |
| `MultiLine` | `FString` | The field shows several lines, for a text such as code |
| `Outline` | `TArray<FVector2>` | The corners around an area on the 2D plane of the scene. The viewport has [handles](../Toolkit/Outlines.md) to change them |
| `Localized("Items.Names")` | `FString`, `TArray<FString>` | Players read the text, so languages can translate it. The name is its category in the language files |
| `Setting` | Settings structs | The property is a setting. Refer to [Settings and Console](SettingsAndConsole.md) |
| `ReadAtStart` | Settings | The setting is read one time, at the start |
| `Cheat` | Settings | Shipping builds use the default of the setting |
| `Preference` | Settings | The setting is a person's own choice. The editor saves it in the user file, not in the project |

A property with `Localized` always holds the source text. A widget that shows the property asks for the translation. Your own code must ask for it, with the same category:

```cpp
const FString Title = Localization.GetText(FText::FromSource(Item.Title, "Items.Names"));
```

`Localization` is the `SLocalizationSubsystem` of the session. Refer to [Localization](Localization.md) for texts in code, and for how to translate them.

`MSTRUCT` takes only `DisplayName`, and for a type of a kind also `Category`, `Tooltip` and `Shows`. `Shows("What")` is for a type that only holds a value of another kind, in its property `What`: people then pick the types of that kind directly, in the same list.

### Types

| Type | In a file |
| --- | --- |
| `bool` | `true` |
| `int32` | `12` |
| `float` | `0.5` |
| `FString` | `"Rock"` |
| `FVector2` | `[1.0, 2.0]` |
| `FVector` | `[1.0, 2.0, 3.0]` |
| `FQuat` | `[0.0, 0.0, 0.0, 1.0]`. The editor shows degrees |
| `FColor` | `"#FF8040FF"`: red, green, blue and alpha |
| `FAssetId`, `TAssetRef` | `"8cf913e2-72b4-4c3a-9218-093f128ead01"` |
| `FEntityRef`, `TBehaviorRef` | The id of the entity. Empty text for none |
| `FCurve` | `"0 1 0 0 cubic; 800 0.25 0 0 linear"` |
| `FInputSource` | `"Keyboard.W"` |
| An enum | `"Large"` |
| A struct with properties | One key for each of its values: `BankSound.Volume = 0.7` |
| `TAnyOf` | `{ Type = "HealEffect", Amount = 25 }`. `{}` for none |
| `TArray` of one of the above, but not of `bool` | `[1.0, 2.0]` |

Other types, such as `int64`, `double` and `TMap`, do not compile as properties. Put a list of lists in a struct.

### Read properties from code

You need this only for tools. `LReflectionLibrary` gives the properties of a type:

```cpp
for (const FPropertyInfo& Property : LReflectionLibrary::GetStruct<CHealthComponent>().Properties)
{
    LLogLibrary::Info(LogGame, "{}", Property.Name);
}
```

`LPropertyTextLibrary` reads and writes the properties as TOML text.

## How it works

1. The compiler sees `MPROPERTY` and `MSTRUCT` as nothing. The build reads them from your headers.
2. For each module, the build writes `<Module>Reflection.cpp`: one table for each type, with its properties and their specifiers.
3. The first call of `GetStruct` runs the table once, with the properties of the base classes first.
4. The editor, the scenes, the prefabs and the save games all use this list.

Private and protected properties work too. Enums get a table of their values. A type, property or value inside `#if` gets the same `#if` in the table.

## Rules

- Put a type with `MPROPERTY` or `MSTRUCT` in a header. The build stops at one in a `.cpp` file.
- A component without properties needs `MSTRUCT()` before its name, so tools can register it.
- A type with properties needs a constructor without arguments.
- A class template cannot have properties.
- A type of a kind can be copied, and has no property with the name `Type`.
- A type that has no table is a link error that names it: `undefined symbol: LReflectionLibrary::DescribeMembers<FMyType>`. Give it `MSTRUCT()`.

## Source

| Type | Responsibility |
| --- | --- |
| `PropertyMarkers.h` | The markers and their specifiers |
| `LReflectionLibrary` | Makes the list of properties of a type from its table |
| `HeaderReader`, `ReflectionTables` | In the build tool: read the markers and write the tables |
| `FPropertyInfo`, `FStructInfo`, `FEnumInfo` | Describe one property, one type or one enum |
| `LPropertyTextLibrary` | Reads and writes properties as text |
| `TAnyOf`, `FAnyValue` | Hold a value of any type of a kind; the second is for code that does not know the kind |
| `MKindRegistry`, `FKindInfo` | The types of each kind, with their names in files |
| `TPropertyType` | Specialize it to make a property of your own value type |

The code is in `Engine/Source/Engine/Core`, in `Reflection`, and in `Engine/Source/Programs/MoonBuild`.
