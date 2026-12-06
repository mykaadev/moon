# Reflection

Reflection lets the engine see a type's members by itself. Mark a member with `MPROPERTY` and, from that one marker, the editor shows it in Details, scenes and prefabs save it, undo restores it, commands set it by name, and Play copies it into the play world. No code is written per type, and nothing is generated before the build: C++26 lets the compiler describe the type.

```cpp
struct MSTRUCT(DisplayName("Health")) FHealthComponent final
{
    /** Hit points left */
    MPROPERTY(EditAnywhere, Category("Health"), ClampMin(0.0f))
    float Health = 100.0f;

    /** Seconds since the last hit; shown, never saved */
    MPROPERTY(VisibleAnywhere, Transient)
    float TimeSinceHit = 0.0f;

    /** No marker: invisible to the engine */
    float CachedRatio = 0.0f;
};
```

The first time code asks for a type, the engine walks its members and keeps the marked ones in a table:

```
FHealthComponent  shown as "Health"
  Health        Float   EditAnywhere · Category "Health" · ClampMin 0
  TimeSinceHit  Float   VisibleAnywhere · Transient
  Defaults      one FHealthComponent made by its default constructor
  WithNew       makes a fresh FHealthComponent with its defaults, for a tool to fill
```

Every tool works from that table alone, so a new component or behavior works in all of them as soon as its members are marked.

## Specifiers

| Specifier | Means |
| --- | --- |
| *(none)* | saved, not shown in the editor |
| `EditAnywhere` | shown and edited in Details |
| `VisibleAnywhere` | shown, read-only |
| `Transient` | never saved |
| `SaveGame` | saved to [save games](SaveGames.md) only |
| `Category("Name")` | the group it shows under |
| `DisplayName("Name")`, `Tooltip("Text")` | the name shown, and the text when the mouse rests on it |
| `ClampMin(V)`, `ClampMax(V)` | the editor keeps numbers between them; both make a slider |
| `AssetType("Kind")` | for an `FAssetId`: the kind of asset it may hold |
| `MeshPartOf("Mesh")` | for an `FString`: names a part of the mesh in the sibling asset id `Mesh`; Details lists that mesh's parts |
| `Redirect("OldName")` | the previous name, so old files still load |
| `EditCondition("bX")`, `"!bX"`, `"Shape == Box \| Sphere"` | Details shows it only when the bool sibling is on, off, or the enum sibling holds one of the values |
| `Units("cm")` | the unit shown next to a number or vector |

Names for people come from the code: `FSpriteComponent` shows as "Sprite", `bIsDead` as "Is Dead".

## What a property may hold

| C++ type | The editor shows |
| --- | --- |
| `bool`, `int32`, `float`, `FString` | a checkbox, number or text field |
| `FVector2`, `FVector` | two or three number fields, edged red, green, blue |
| `FQuat` | roll, pitch and yaw, in degrees |
| `FColor` | a swatch and its `#RRGGBBAA` text |
| `TAssetRef<T>`, `FAssetId` | a picker of the project's assets of that kind, with pictures |
| `FEntityRef`, `TBehaviorRef<T>` | a picker of the world's entities (for a behavior, only those that have one) |
| any `enum class` | a menu of its values |
| `FCurve` | a small graph that opens the curve editor |
| a struct with properties of its own | its properties, indented |
| `TArray` of any of these | "N items", a **+** that adds one, then each element as `[0]`, `[1]`; right-click an element to remove or move it |

A marker on any other type, such as a pointer or a list of lists, stops the build with a message.

```cpp
MPROPERTY(EditAnywhere)
ECollider3DShape Shape = ECollider3DShape::Sphere;

MPROPERTY(EditAnywhere, Units("cm"), EditCondition("Shape == Sphere | Capsule"))
float Radius = 50.0f;

MPROPERTY(EditAnywhere)
TArray<FScatterMesh> Meshes;
```

A condition only hides the row: files and commands still read and write the value. When several selected entities disagree on the sibling, the row shows. A condition that names a sibling the struct does not have stops the program at its first start, with a message.

## Saving as text

Scenes, prefabs, save games and undo all write properties the same way: TOML, one line per value that **differs from the default**, in declaration order.

```toml
Health = 40.0
Local.Location = [0.0, 120.0, 0.0]
Tint = "#FF8000FF"
```

So a file shows exactly what was changed, and saving twice gives the same bytes. Floats keep every bit; asset and entity references are their ids.

A list of values is an array. A list of structs is an array of tables after the table's own keys, each element with only what differs from its type's defaults:

```toml
[Components.AutopilotRoute]
Points = [[900.0, 1650.0, 0.0], [1400.0, 300.0, 0.0]]

[Components.RockScatter]
Count = 12000

[[Components.RockScatter.Meshes]]
Mesh = "e8e303ff-9508-4098-acde-cece667a157c"
Weight = 4.0
```

A list in a file replaces the whole list; a missing one keeps the default. A prefab instance that changes one element saves the whole list. A key the type does not have, such as a misspelled `Wieght`, is skipped with a warning that names the object and the key. In commands an element has its index: `property.set --path=RockScatter.Meshes[1].Weight --value=2`.

## Components and behaviors in tools

A type the editor should offer is registered once, in the game's `RegisterComponents`:

```cpp
Types.Register<FHealthComponent>();
Types.Register<MShipController>();
```

The registry then lets tools add, remove, show and save it by name. It also copies an entity's parts to another through the table (`CopyParts`), which is how duplicates, paste and new prefab instances are made: saved values are copied, and references to entities inside the copy point at the copies.

## Good habits

- Mark what a person tunes or a file must keep. Leave plain what the code works out each step.
- Give every member a default: it is what a new component starts with, and what keeps it out of the file.
- `Transient` for runtime state you want to see in Details while the game plays.
- Add `Redirect` when renaming a member that saved files already hold.

## Next

[Guide 6](../Guides/06-YourFirstBehavior.md) marks a behavior's properties and edits them in Details.
