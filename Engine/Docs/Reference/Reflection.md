# Reflection

Reflection lets the engine see a type's members by itself. Mark a member with `MPROPERTY`, and from that one marker the editor shows and edits it, [scenes](Scenes.md) save it, [undo](Commands.md#transactions) restores it, commands set it by name, and the Play copy carries it into the play world. Nobody writes code for any of that per type. [Guide 13](../Guides/13-ReflectingComponents.md) marks a component and edits it in the editor.

```cpp
struct MSTRUCT(DisplayName("Health")) FHealthComponent final
{
    MPROPERTY(EditAnywhere, Category("Health"), ClampMin(0.0f))
    float Health = 100.0f;

    MPROPERTY(VisibleAnywhere, Transient)
    float TimeSinceLastHit = 0.0f;

    float CachedRatio = 0.0f; // no marker: invisible to the engine
};
```

## How it works

C++26 lets code ask the compiler about a type while the program is being compiled: which members it has, their names, their types, and the markers on them. `MPROPERTY(...)` is such a marker. When code first asks for a type's description, the engine walks its members, keeps the marked ones, and builds a table:

```
FHealthComponent  (shown as "Health")
  Health             Float   EditAnywhere, Category "Health", ClampMin 0      address in an instance: a function
  TimeSinceLastHit   Float   VisibleAnywhere, Transient                      address in an instance: a function
  Defaults: one FHealthComponent made by its default constructor
```

Each row knows how to find its member inside any instance of the type, how to compare two values and how to copy one. Every tool works from this table alone: the Details panel walks the rows and draws a field for each kind; the scene writer walks the rows and writes each value that differs from the one in `Defaults`; undo writes the rows as text before a change and reads them back after. A new component or behaviour works in all of them the moment its members are marked.

- **Everything happens in the compiler.** No step runs before the build, and no file is generated. The table is built once, the first time code asks for it, and lives until the program ends.
- **Private members can be properties.** The marker is what counts, not whether the member is public.
- **Inherited properties come first.** A type's table includes the marked members of the classes it derives from, before its own. Every [behaviour](World.md#behaviours-and-tick-groups) so has `bEnabled`, from `MBehaviour`, shown as **Enabled**: a behaviour that is switched off is saved that way.

### What it gives, and what it costs

| Gives | Because |
| --- | --- |
| **One marker, every tool** | the editor, saving, undo, commands and the Play copy all read the same table |
| **Nothing to keep in step** | the table comes from the type itself, so renaming or adding a member cannot leave a hand-written list behind |
| **Stable files** | only values that differ from the defaults are written, in declaration order, so a saved file shows what was changed and changes only where something did |

| Costs | So |
| --- | --- |
| **A compiler with reflection** | the build needs GCC 16.2 with `-freflection` ([Compilers](#compilers)) |
| **Only the kinds the engine knows** | a property holds one of the [kinds below](#what-a-property-may-hold); a marker on a pointer or a container stops the build with a message |
| **A default constructor** | the table keeps one instance made by it as the defaults, so the type must have one, and whatever it does runs once, at the first use |
| **Types known when the program is built** | a type exists for tools once it is compiled in and [registered](#components-and-behaviours-in-tools); nothing makes new types while the program runs |

### How to use it

- Mark what a person tunes or what a file must keep: speeds, colors, sizes, references to assets and entities. Leave plain what the code works out each step.
- Use `EditAnywhere` for what designers change, `VisibleAnywhere` for what they should see but not change, and `Transient` for runtime state that is shown but never saved.
- Give every member a default value. The default is what a new component starts with, and what keeps it out of the file until someone changes it.
- When you rename a member that files already hold, add `Redirect("OldName")`, so old files still load.

## Specifiers

| Specifier | Means |
| --- | --- |
| *(none)*: `MPROPERTY()` | a property: saved, not shown in the editor |
| `EditAnywhere` | shown and edited in the editor |
| `VisibleAnywhere` | shown in the editor, read-only |
| `Transient` | never saved |
| `SaveGame` | saved only to save games |
| `Category("Name")` | the group it shows under |
| `DisplayName("Name")` | the name shown in place of the member's |
| `Tooltip("Text")` | shown when the mouse rests on it |
| `ClampMin(Value)`, `ClampMax(Value)` | the editor keeps numbers within these |
| `AssetType("Kind")` | for an `FAssetId`, the kind of asset it may hold, by the name `.meta` files write (`Texture`, `Flipbook`, `Sound`, `Prefab`, …); the editor's picker offers only those |
| `Redirect("OldName")` | the member's previous name, so old files still load |

`MSTRUCT(...)` takes `DisplayName` for the type, written between `struct` and the type's name. Without it, the type's name for people drops the prefix and the word Component: `FSpriteComponent` shows as "Sprite". A member's name gets spaces between its words, and a bool loses its `b`: `bIsDead` shows as "Is Dead".

## What a property may hold

| Kind | C++ type | The editor shows |
| --- | --- | --- |
| `Bool` | `bool` | a checkbox |
| `Int32` | `int32` | a whole-number field |
| `Float` | `float` | a number field; with both `ClampMin` and `ClampMax`, a slider beside it |
| `String` | `FString` | a text field |
| `Vector2`, `Vector` | `FVector2`, `FVector` | two or three number fields |
| `Rotation` | `FQuat` | roll, pitch and yaw, in degrees |
| `Color` | `FColor` | a swatch that opens a picker, and its `#RRGGBBAA` text, which can be typed |
| `AssetId` | `FAssetId` | the asset's file name, and a menu of the project's assets |
| `EntityRef` | [`FEntityRef`](Scenes.md#entity-ids-and-references) | the entity's name, and a menu of the world's entities |
| `Enum` | any `enum class` | the value's name with spaces ("Very Large"), and a menu of the enum's values |
| `Curve` | [`FCurve`](CoreUtilities.md#fcurve) | a small graph of the curve, which opens the curve editor |
| `Struct` | a struct with properties of its own, such as `FTransform` | its properties, indented |

`MPROPERTY` on a member of any other type stops the build with a message. A module can add a value type by specializing `TPropertyKind`, as the asset module does for `FAssetId`; a type whose kind the engine cannot write by itself also gives `ToText` and `FromText`:

```cpp
template <>
struct TPropertyKind<FAssetId>
{
    static constexpr EPropertyKind Kind = EPropertyKind::AssetId;
    static FString ToText(const FAssetId& Value) { return Value.ToString(); }
    static TOptional<FAssetId> FromText(FStringView Text) { return FAssetId::Parse(Text); }
};
```

## Reading a type

```cpp
const FStructInfo& Health = FReflection::GetStruct<FHealthComponent>();
for (const FPropertyInfo& Property : Health.Properties)
{
    if (Property.Kind == EPropertyKind::Float)
    {
        float& Value = Property.Get<float>(&Component);
    }
}
```

| Call | Gives |
| --- | --- |
| `FReflection::GetStruct<T>()` | the type's description, built once at the first call: its `Name`, `DisplayName`, `Properties` in declaration order, and `Defaults`, an instance made by its default constructor |
| `FReflection::IsReflected<T>()` | true when the type has at least one `MPROPERTY` (at compile time) |
| `Property.Get<T>(Object)`, `Property.GetAddress(Object)` | the property's value in an instance |
| `FReflection::IsDefault(Struct, Property, Object)`, `ResetToDefault(...)` | whether the value is the default; set it back |
| `FReflection::IsEqual(Property, A, B)`, `Copy(Property, To, From)` | compare and copy one property between instances; a struct goes property by property |

An `FPropertyInfo` also holds the specifiers: `DisplayName`, `Category`, `Tooltip`, `Redirect`, `bEditable`, `bVisible`, `bTransient`, `bSaveGame`, `ClampMin` and `ClampMax`.

## Saving as text

`FPropertyText` writes a reflected value as TOML and reads it back:

```cpp
const FStructInfo& Health = FReflection::GetStruct<FHealthComponent>();
const FString Text = FPropertyText::Write(Health, &Component);   // "Health = 40.0\n"
TResult<void> Loaded = FPropertyText::Read(Health, &Other, Text);
```

Only the values that differ from the type's defaults are written, one line each, in declaration order, so a file shows what was changed and comes out the same every time. A struct inside writes its values with dotted keys, such as `Local.Location = [0.0, 120.0, 0.0]`.

| Kind | Written as |
| --- | --- |
| `Bool`, `Int32` | `true`, `42` |
| `Float` | the fewest digits that read back to the same bits: `0.1`, `1e+20`, `-0.0` |
| `String` | in quotes, with escapes: `"A \"name\""` |
| `Vector2`, `Vector` | an array: `[1.0, 2.0, 3.0]` |
| `Rotation` | the quaternion: `[X, Y, Z, W]` |
| `Color` | `"#RRGGBBAA"` |
| `AssetId`, `EntityRef` | the GUID text; an empty reference is `""` |
| `Curve` | the keys in quotes, each "time value arrive-slope leave-slope mode", separated by `;`: `"0 1 0 0 cubic; 800 0.25 0 0 linear"` |
| `Enum` | the value's name in quotes: `"Large"`. A number is read too; a name the enum does not have fails and lists the names |

| Call | Does |
| --- | --- |
| `Write(Struct, Object, bForSaveGame = false)` | the text; `Transient` properties are never written, `SaveGame` ones only when `bForSaveGame` |
| `Read(Struct, Object, Document, TableName = "")` | reads from the table `[TableName]`, or from the top of the document. A missing value keeps what the object holds, an unknown key is ignored, and a `Redirect` name is read too. Fails on text that is not TOML, a missing table, or a value of the wrong form, naming the key |
| `GetTableNames(Document)` | the names of the document's tables, sorted |
| `WriteValue(Property, Value)` | one value as TOML |

Saving and reading again gives the same text, byte for byte; the engine's tests check it for every kind, and every finite float comes back with the same bits.

## Components and behaviours in tools

Reflection describes a type; the application's [component registry](World.md#worlds-in-tools), `Application.GetComponentTypes()`, says which types tools offer on entities. The world's own components are in it from the start: name, transform, sprite and camera. A game registers its own in a static function of its game class, which `IMPLEMENT_GAME` finds; the engine calls it before the game's startup scene loads, and the editor when it opens:

```cpp
static void RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FShipComponent>();
}
```

Each `FComponentType` has the reflected `Struct`, and `Find`, `Add` and `Remove` for an entity, so the editor's [Details](Editor.md#details) can show every registered component of an entity and add new ones without naming their types. Only a type with at least one `MPROPERTY` can be registered.

A [behaviour](World.md#behaviours-and-tick-groups) registers the same way, with the same call, and its `MPROPERTY` variables are then shown, edited, saved and undone as a component's are. Its `FComponentType` has `bBehaviour` set. An entity has one behaviour of each registered type in tools; its `Find` gives the behaviour of exactly that type, not one derived from it. A behaviour that tools add needs a constructor without arguments:

```cpp
class MShipController final : public MBehaviour
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override;

    MPROPERTY(EditAnywhere, ClampMin(0.0f))
    float Thrust = 900.0f;
};

Types.Register<MShipController>();
```

## Compilers

The build uses GCC 16.2 with `-freflection`. An IDE's code model that lacks GCC's reflection library sees `MPROPERTY` and `MSTRUCT` as nothing, so headers still parse there; `ENGINE_WITH_REFLECTION` is 1 only when the markers are read.

## What comes next

[Scenes](Scenes.md) save each entity as property text, a table per component; [commands and undo](Commands.md#transactions) keep each change the same way. Next: schema versions, when a component's layout first changes.
