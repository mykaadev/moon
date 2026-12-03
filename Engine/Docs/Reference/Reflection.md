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
| `Redirect("OldName")` | the previous name, so old files still load |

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

A marker on any other type, such as a pointer or a `TArray`, stops the build with a message.

## Saving as text

Scenes, prefabs, save games and undo all write properties the same way: TOML, one line per value that **differs from the default**, in declaration order.

```toml
Health = 40.0
Local.Location = [0.0, 120.0, 0.0]
Tint = "#FF8000FF"
```

So a file shows exactly what was changed, and saving twice gives the same bytes. Floats keep every bit; asset and entity references are their ids.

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
