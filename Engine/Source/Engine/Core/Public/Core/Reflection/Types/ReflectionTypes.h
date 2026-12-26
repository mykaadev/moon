#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Math/Types/FColor.h"
#include "Core/Math/Types/FQuat.h"
#include "Core/Math/Types/FVector.h"
#include "Core/Math/Types/FVector2.h"
#include "Core/Reflection/Types/PropertyMarkers.h"
#include "Core/Strings/Types/FString.h"
#include "Core/Templates/Types/TOptional.h"
#include "Core/Templates/Types/Utility.h"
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
    List,      // TArray of one of the other types, but List and Bool
    AnyOf,     // TAnyOf, a value of any type of a kind, or nothing
};

// The type of a value type a property may hold; modules specialize it to add their own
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
concept IsPropertyValue = requires { TPropertyType<ValueType>::Type; };
