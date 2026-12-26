#pragma once

#include "Core/Reflection/Types/FReflectionInfo.h"

// An object of a reflected type that the code knows only by its description
class MStructObject final
{
public: // Functions
    /** Holds nothing */
    MStructObject() = default;

    /** Makes an object of InStruct with its default values */
    explicit MStructObject(const FStructInfo& InStruct)
        : Struct(&InStruct)
        , Object(InStruct.MakeNew())
    {
    }

    /** Destroys the object */
    ~MStructObject()
    {
        if (Object != nullptr)
        {
            Struct->Destroy(Object);
        }
    }

    MStructObject(const MStructObject&) = delete;
    MStructObject& operator=(const MStructObject&) = delete;

    /** Takes over the object of Other, which then holds nothing */
    MStructObject(MStructObject&& Other) noexcept
        : Struct(Other.Struct)
        , Object(Other.Object)
    {
        Other.Object = nullptr;
    }

    /** Takes over the object of Other, which gets this one's */
    MStructObject& operator=(MStructObject&& Other) noexcept
    {
        Swap(Struct, Other.Struct);
        Swap(Object, Other.Object);
        return *this;
    }

    /** The object, or null */
    [[nodiscard]] void* Get() const { return Object; }

    /** The description of the object's type, or null */
    [[nodiscard]] const FStructInfo* GetStruct() const { return Struct; }

private: // Variables
    /** The description of the object's type */
    const FStructInfo* Struct = nullptr;

    /** The object, which this owns */
    void* Object = nullptr;
};
