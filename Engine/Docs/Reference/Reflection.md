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

[Components.Scatter]
Density = 0.066

[[Components.Scatter.Meshes]]
Mesh = "e8e303ff-9508-4098-acde-cece667a157c"
Weight = 4.0
```

A list in a file replaces the whole list; a missing one keeps the default. A prefab instance that changes one element saves the whole list. A key the type does not have, such as a misspelled `Wieght`, is skipped with a warning that names the object and the key. In commands an element has its index: `property.set --path=Scatter.Meshes[1].Weight --value=2`.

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

## How it works inside

### The table, built once

`MPROPERTY(EditAnywhere, ClampMin(0.0f))` becomes plain C++26 annotations, one per specifier: `[[=FPropertySpecifiers::Property, =FPropertySpecifiers::EditAnywhere, =FPropertySpecifiers::ClampMin(0.0f)]]`. A compiler without reflection, such as an IDE's code model, reads the markers as nothing, so headers still parse there.

```
build                          first FReflection::GetStruct<T>()     every use after
─────                          ─────────────────────────────────     ───────────────
MPROPERTY(...) → annotations   walk the members, bases first         Details, files, undo,
template for over members ───► keep the marked ones                  commands, copies,
static_assert on bad types     one static T{} as Defaults ─────────► all read the same
                               check edit conditions                 FStructInfo
```

`GetStruct<T>()` keeps the table in a static that the first call fills. At build time, a `template for` loop visits each data member, those of base classes first, and skips any without the `Property` annotation. Each marked member becomes one `FPropertyInfo`:

| Field | Comes from |
| --- | --- |
| `Kind` | the member's C++ type: a type with a `TPropertyKind`, an `enum`, a `TArray`, or a struct with properties of its own |
| `Name`, `DisplayName`, `Category`, `Units`… | the member's name and its text specifiers |
| `bEditable`, `bVisible`, `bTransient`, `bSaveGame`, `ClampMin`, `ClampMax` | the flag and limit specifiers |
| `GetAddress` | a function made for that member: object in, the member's address out |
| `AreValuesEqual`, `CopyValue` | functions made for the member's type; a struct has none and compares and copies property by property |
| `Struct`, `Enum`, `List` | the inner type's own table, also built once |
| `SourceFile`, `SourceLine` | where the member is declared; Details' **Show in C++ Source** opens it |

`Defaults` is one instance made by the default constructor, kept for the whole run. It is what "differs from the default" compares against and what **Reset to Default** copies from. A `TArray` gets an `FListInfo`: one property that describes an element, plus functions to count, reach, resize and move elements.

A type the table cannot hold (a pointer, a list of lists) stops the build with a `static_assert` that says what to use. Mistakes the compiler cannot see, such as an edit condition naming a missing sibling, are checked when the table is built, which for registered types is as the program starts.

| A table built once from the compiler | |
| --- | --- |
| What it buys | no generated files and no build step; a new property works in every tool as soon as it is marked; a type's table costs one walk per run |
| The catch | needs a compiler with C++26 reflection (GCC 16 with `-freflection`); every value is reached through an untyped address and a function pointer, which is fine for tools and files but much slower than reading the member, so gameplay reads its members directly |
| How to see it | Details shows the table row by row; right-click a row for **Show in C++ Source** |

### Edit conditions

When the table is built, each condition is resolved once into the sibling's index and the values that show the row, as numbers: `"bHasShadow"` keeps `[1]`, `"!bHasShadow"` keeps `[0]`, and `"Shape == Box | Sphere"` keeps the two enum values. Drawing a row then reads one bool or enum and looks for it in that short list: no text is parsed per frame.

### Text in and out

`FPropertyText` turns an object into TOML and back. Writing walks the table in order:

```
for each property
  Transient, or SaveGame outside a save game  → skip
  same as Defaults                            → skip
  a struct                                    → its own properties as "Key.Inner = …"
  a list of structs                           → [[Table.Key]] blocks after the table's keys
  anything else                               → "Key = value"
```

Reading parses the whole text, then looks up each property's key, or its `Redirect` when the key is missing, and writes the value through `GetAddress`. A key that is not in the file leaves the value as it was, so a new object keeps its default. Keys the type does not have are handed back to the caller, which warns.

Floats are written with the fewest digits that read back to the same bits. The TOML reader gives every number as a double, and narrowing a double to a float would round a second time, so the reader turns the double back into its shortest text and reads that as a float, rounding once.

Who uses which call:

| Call | Used by |
| --- | --- |
| `Write` | scenes and prefabs (each component's table), save games, undo (each entity's state before and after) |
| `WriteDifferences` | a prefab instance or nested scene: only what differs from its source |
| `WriteValue`, `ReadValue` | one value: commands such as `property.set`, and Details' **Copy Value** and **Paste Value** |
| `WriteDocument`, `ReadDocument` | a file of one table: the [game settings](Assets.md#game-settings) and the editor's session |

Copies between entities (duplicate, paste, Play, new prefab instances) do not go through text: `FReflection::Copy` copies each saved property in memory, and references to copied entities are pointed at the copies.

| Only differences saved | |
| --- | --- |
| What it buys | small files that show exactly what was changed; saving twice gives the same bytes, so version control shows real changes only; a changed default reaches every file that never set the value |
| The catch | changing a default changes every object that kept it, often silently; a list that differs is written whole |
| How to see it | Details marks each value that differs from its default or its prefab, and its **Changed** button shows only those; a row's right-click menu has **Reset to Default** and **Revert to Prefab Value**, each naming the value it goes back to |

## Next

[Guide 6](../Guides/06-YourFirstBehavior.md) marks a behavior's properties and edits them in Details.
