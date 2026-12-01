# Reflection

Reflection lets the engine see a type's members: the editor shows and edits them, and saving writes them. Mark a member with `MPROPERTY`, and C++26 static reflection reads the marker at compile time; there is no code generator, no generated file and no base class. [Guide 13](../Guides/13-ReflectingComponents.md) marks a component and edits it in the editor; the [Engine Guide](../Design/EngineGuide.md#6-reflection-and-serialization-planned) has the design.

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
| `Redirect("OldName")` | the member's previous name, so old files still load |

`MSTRUCT(...)` takes `DisplayName` for the type, written between `struct` and the type's name. Without it, the type's name for people drops the prefix and the word Component: `FSpriteComponent` shows as "Sprite". A member's name gets spaces between its words, and a bool loses its `b`: `bIsDead` shows as "Is Dead".

## What a property may hold

| Kind | C++ type | The editor shows |
| --- | --- | --- |
| `Bool` | `bool` | a checkbox |
| `Int32` | `int32` | a whole-number field |
| `Float` | `float` | a number field |
| `String` | `FString` | a text field |
| `Vector2`, `Vector` | `FVector2`, `FVector` | two or three number fields |
| `Rotation` | `FQuat` | roll, pitch and yaw, in degrees |
| `Color` | `FColor` | a swatch that opens a picker, and the channels |
| `AssetId` | `FAssetId` | the asset's file name, and a menu of the project's assets |
| `Struct` | a struct with properties of its own, such as `FTransform` | its properties, indented |

`MPROPERTY` on a member of any other type stops the build with a message. A module can add a value type by specializing `TPropertyKind`, as the asset module does for `FAssetId`.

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

## Components in tools

The application's [component registry](World.md#worlds-in-tools), `Application.GetComponentTypes()`, lists the component types that tools can show, edit and save. The world's own components are in it from the start: name, transform, sprite and camera. A game registers its own in `OnStart`:

```cpp
Application.GetComponentTypes().Register<FShipComponent>();
```

Each `FComponentType` has the reflected `Struct`, and `Find`, `Add` and `Remove` for an entity, so the editor's [Details](Editor.md#details) can show every registered component of an entity and add new ones without naming their types. Only a type with at least one `MPROPERTY` can be registered.

## Compilers

The build uses GCC 16.2 with `-freflection`. An IDE's code model that lacks GCC's reflection library sees `MPROPERTY` and `MSTRUCT` as nothing, so headers still parse there; `ENGINE_WITH_REFLECTION` is 1 only when the markers are read.

## What comes next

Saving and loading reflected types as TOML, with only the values that differ from the defaults (next in this step); entity references; then levels, which save the edit world one entity at a time.
