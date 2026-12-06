#pragma once

#include "Misc/Library/FCheck.h"
#include "Templates/Utility.h"

#include <concepts>
#include <memory>

// Sole owner of a heap object. The object is destroyed when its TUniquePtr is destroyed
// or reset. Can be moved, never copied
//
//     TUniquePtr<MEnemy> Enemy = MakeUnique<MEnemy>(SpawnPoint);
//     Enemy->Update(DeltaTime);
//     TUniquePtr<MEnemy> NewOwner = MoveTemp(Enemy);   // Enemy is now empty
//
// A TUniquePtr<Derived> converts to a TUniquePtr<Base>
template <typename ObjectType>
class TUniquePtr final
{
public: // Functions
    /** Constructor */
    constexpr TUniquePtr() = default;

    /** Constructor */
    constexpr TUniquePtr(decltype(nullptr))
    {
    }

    /** Constructor. Takes ownership of Object, which must come from new */
    explicit TUniquePtr(ObjectType* Object)
        : Pointer(Object)
    {
    }

    /** Constructor. Takes the object of Other, which holds a derived type */
    template <typename OtherType>
        requires std::convertible_to<OtherType*, ObjectType*>
    TUniquePtr(TUniquePtr<OtherType>&& Other)
        : Pointer(MoveTemp(Other.Pointer))
    {
    }

    TUniquePtr(TUniquePtr&&) = default;
    TUniquePtr& operator=(TUniquePtr&&) = default;
    TUniquePtr(const TUniquePtr&) = delete;
    TUniquePtr& operator=(const TUniquePtr&) = delete;

    /** Destroys the current object and takes the object of Other, which holds a derived type */
    template <typename OtherType>
        requires std::convertible_to<OtherType*, ObjectType*>
    TUniquePtr& operator=(TUniquePtr<OtherType>&& Other)
    {
        Pointer = MoveTemp(Other.Pointer);
        return *this;
    }

    /** The object, or null */
    [[nodiscard]] ObjectType* Get() const { return Pointer.get(); }

    /** True when an object is owned */
    [[nodiscard]] bool IsValid() const { return Pointer != nullptr; }

    /** True when an object is owned */
    explicit operator bool() const { return IsValid(); }

    /** Destroys the current object and takes ownership of NewObject, or holds nothing */
    void Reset(ObjectType* NewObject = nullptr) { Pointer.reset(NewObject); }

    /** Gives up ownership without destroying the object, and returns it */
    [[nodiscard]] ObjectType* Release() { return Pointer.release(); }

    /** The object. Checks that one is owned */
    [[nodiscard]] ObjectType& operator*() const
    {
        ENGINE_CHECKF(IsValid(), "An empty TUniquePtr was dereferenced.");
        return *Pointer;
    }

    /** The object. Checks that one is owned */
    [[nodiscard]] ObjectType* operator->() const
    {
        ENGINE_CHECKF(IsValid(), "An empty TUniquePtr was dereferenced.");
        return Pointer.get();
    }

    /** True when no object is owned */
    [[nodiscard]] bool operator==(decltype(nullptr)) const { return Pointer == nullptr; }

    /** True when both point to the same object */
    template <typename OtherType>
    [[nodiscard]] bool operator==(const TUniquePtr<OtherType>& Other) const
    {
        return Get() == Other.Get();
    }

private:
    // Converting constructors read the pointer of other TUniquePtr types
    template <typename OtherType>
    friend class TUniquePtr;

private: // Variables
    /** The owned object */
    std::unique_ptr<ObjectType> Pointer;
};

/** Creates an object on the heap from Arguments and returns its owner */
template <typename ObjectType, typename... ArgTypes>
[[nodiscard]] TUniquePtr<ObjectType> MakeUnique(ArgTypes&&... Arguments)
{
    return TUniquePtr<ObjectType>(new ObjectType(Forward<ArgTypes>(Arguments)...));
}
