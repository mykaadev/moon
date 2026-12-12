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
enum class EPropertyType : uint8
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
    List,      // TArray of one of the types above, but List and Bool
};

// The type of a value type that a property may hold. The types above have one; a module adds
// its own value types by specializing it, as the asset module does for FAssetId. A type
// whose type the engine cannot write by itself, such as an asset id, also says how it reads
// and writes as text:
//
//     template <> struct TPropertyType<FAssetId>
//     {
//         static constexpr EPropertyType Type = EPropertyType::AssetId;
//         static FString ToText(const FAssetId& Value) { return Value.ToString(); }
//         static TOptional<FAssetId> FromText(FStringView Text) { return FAssetId::Parse(Text); }
//     };
template <typename ValueType>
struct TPropertyType;

template <>
struct TPropertyType<bool>
{
    static constexpr EPropertyType Type = EPropertyType::Bool;
};

template <>
struct TPropertyType<int32>
{
    static constexpr EPropertyType Type = EPropertyType::Int32;
};

template <>
struct TPropertyType<float>
{
    static constexpr EPropertyType Type = EPropertyType::Float;
};

template <>
struct TPropertyType<FString>
{
    static constexpr EPropertyType Type = EPropertyType::String;
};

template <>
struct TPropertyType<FVector2>
{
    static constexpr EPropertyType Type = EPropertyType::Vector2;
};

template <>
struct TPropertyType<FVector>
{
    static constexpr EPropertyType Type = EPropertyType::Vector;
};

template <>
struct TPropertyType<FQuat>
{
    static constexpr EPropertyType Type = EPropertyType::Rotation;
};

template <>
struct TPropertyType<FColor>
{
    static constexpr EPropertyType Type = EPropertyType::Color;
};

// A value type with a type of its own
template <typename ValueType>
concept CPropertyValue = requires { TPropertyType<ValueType>::Type; };
