#pragma once

#include "Core/Reflection/Types/FKindInfo.h"

// What a TAnyOf holds, for code that knows its kind only at run time: one object of a type of the kind, or nothing
class FAnyValue
{
public: // Functions
    /** Holds nothing */
    FAnyValue() = default;

    /** Destroys the object */
    ~FAnyValue() { DestroyObject(); }

    /** Copies the object of Other */
    FAnyValue(const FAnyValue& Other);

    /** Takes over the object of Other, which then holds nothing */
    FAnyValue(FAnyValue&& Other) noexcept;

    /** Copies the object of Other */
    FAnyValue& operator=(const FAnyValue& Other);

    /** Takes over what Other holds, which gets what this one held */
    FAnyValue& operator=(FAnyValue&& Other) noexcept;

    /** True when both hold the same type, with equal properties, or nothing */
    [[nodiscard]] bool operator==(const FAnyValue& Other) const;

    /** True when it holds an object */
    [[nodiscard]] bool IsSet() const { return Object != nullptr; }

    /** The type of the object, or null */
    [[nodiscard]] const FKindType* GetType() const { return Type; }

    /** The description of the object's type, or null */
    [[nodiscard]] const FStructInfo* GetStruct() const { return Type != nullptr ? Type->Struct : nullptr; }

    /** The object, or null */
    [[nodiscard]] void* GetAddress() { return Object; }

    /** The object, or null */
    [[nodiscard]] const void* GetAddress() const { return Object; }

    /** The value that people see: the one that the object holds for a type that Shows it, or this one */
    [[nodiscard]] const FAnyValue& GetShown() const;

    /** Holds nothing, and forgets text that it kept */
    void Reset();

    /** Holds a new object of NewType, with its defaults */
    void SetType(const FKindType& NewType);

    /** Holds a new object of NewType, which takes the values of the properties that the present one has too */
    void ChangeType(const FKindType& NewType);

    /** Keeps Text of a file that cannot be read: all of the value when it holds no object, else more keys of it */
    void Keep(FString Text, FString Why);

    /** The text that Keep took, which saving writes back; empty for none */
    [[nodiscard]] const FString& GetKeptText() const { return KeptText; }

    /** Why it keeps text, such as "has 'Amout', which Heal does not have"; empty when it keeps none */
    [[nodiscard]] const FString& GetProblem() const { return Problem; }

protected: // Functions
    /** Holds NewObject, an object of NewType that MakeNew or CopyObject made */
    void SetObject(const FKindType& NewType, void* NewObject);

private: // Functions
    /** Destroys the object, if any, and leaves its address */
    void DestroyObject();

private: // Variables
    /** The type of the object, or null */
    const FKindType* Type = nullptr;

    /** The object, which this owns, or null */
    void* Object = nullptr;

    /** Text of a file that nothing can read now */
    FString KeptText;

    /** Why there is KeptText */
    FString Problem;
};
