#pragma once

#include "Containers/TArray.h"
#include "Math/FColor.h"
#include "Math/FQuat.h"
#include "Math/FVector.h"
#include "Math/FVector2.h"
#include "Reflection/PropertyMarkers.h"
#include "Strings/FString.h"
#include "Templates/TOptional.h"
#include "Templates/Utility.h"
#include <type_traits>

// What a property holds, which tells tools how to show it and saving how to write it
enum class EPropertyKind : uint8
{
    Bool,
    Int32,
    Float,
    String,   // FString
    Vector2,  // FVector2
    Vector,   // FVector
    Rotation, // FQuat, shown as roll, pitch and yaw in degrees
    Color,    // FColor
    AssetId,   // FAssetId, the identity of an asset
    EntityRef, // FEntityRef, an entity of the same world, by its id
    Enum,      // an enum: one of its named values
    Curve,     // FCurve, a value that changes over a range
    Name,      // a value written as one name, such as the input "Keyboard.W"
    Struct,    // a type with properties of its own
    List,      // TArray of one of the kinds above, but List and Bool
};

// The kind of a value type that a property may hold. The types above have one; a module adds
// its own value types by specializing it, as the asset module does for FAssetId. A type
// whose kind the engine cannot write by itself, such as an asset id, also says how it reads
// and writes as text:
//
//     template <> struct TPropertyKind<FAssetId>
//     {
//         static constexpr EPropertyKind Kind = EPropertyKind::AssetId;
//         static FString ToText(const FAssetId& Value) { return Value.ToString(); }
//         static TOptional<FAssetId> FromText(FStringView Text) { return FAssetId::Parse(Text); }
//     };
template <typename ValueType>
struct TPropertyKind;

template <>
struct TPropertyKind<bool>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Bool;
};

template <>
struct TPropertyKind<int32>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Int32;
};

template <>
struct TPropertyKind<float>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Float;
};

template <>
struct TPropertyKind<FString>
{
    static constexpr EPropertyKind Kind = EPropertyKind::String;
};

template <>
struct TPropertyKind<FVector2>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Vector2;
};

template <>
struct TPropertyKind<FVector>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Vector;
};

template <>
struct TPropertyKind<FQuat>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Rotation;
};

template <>
struct TPropertyKind<FColor>
{
    static constexpr EPropertyKind Kind = EPropertyKind::Color;
};

// A value type with a kind of its own
template <typename ValueType>
concept CPropertyValue = requires { TPropertyKind<ValueType>::Kind; };
