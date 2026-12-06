#pragma once

#include "CoreTypes.h"
#include "Misc/Library/FCheck.h"
#include "Templates/TUniquePtr.h"
#include "Templates/Utility.h"

#include <concepts>
#include <memory>

// One of several owners of a heap object. The object is destroyed when its last
// TSharedPtr goes away. Use it only when ownership is truly shared
//
//     TSharedPtr<FTexture> Texture = MakeShared<FTexture>(Size);
//     TSharedPtr<FTexture> AlsoOwner = Texture;   // two owners now
template <typename ObjectType>
class TSharedPtr final
{
public: // Functions
    /** Constructor */
    TSharedPtr() = default;

    /** Constructor */
    TSharedPtr(decltype(nullptr))
    {
    }

    /** Constructor. Shares the object of Other, which holds a derived type */
    template <typename OtherType>
        requires std::convertible_to<OtherType*, ObjectType*>
    TSharedPtr(const TSharedPtr<OtherType>& Other)
        : Pointer(Other.Pointer)
    {
    }

    /** Constructor. Takes over the share of Other, which holds a derived type */
    template <typename OtherType>
        requires std::convertible_to<OtherType*, ObjectType*>
    TSharedPtr(TSharedPtr<OtherType>&& Other)
        : Pointer(MoveTemp(Other.Pointer))
    {
    }

    /** Constructor. Takes over the object of Unique, which then holds nothing */
    template <typename OtherType>
        requires std::convertible_to<OtherType*, ObjectType*>
    TSharedPtr(TUniquePtr<OtherType>&& Unique)
        : Pointer(Unique.Release())
    {
    }

    /** The object, or null */
    [[nodiscard]] ObjectType* Get() const { return Pointer.get(); }

    /** True when an object is owned */
    [[nodiscard]] bool IsValid() const { return Pointer != nullptr; }

    /** True when an object is owned */
    explicit operator bool() const { return IsValid(); }

    /** Stops owning the object, and destroys it when this was the last owner */
    void Reset() { Pointer.reset(); }

    /** How many TSharedPtrs own the object */
    [[nodiscard]] int32 GetOwnerCount() const { return static_cast<int32>(Pointer.use_count()); }

    /** The object. Checks that one is owned */
    [[nodiscard]] ObjectType& operator*() const
    {
        ENGINE_CHECKF(IsValid(), "An empty TSharedPtr was dereferenced.");
        return *Pointer;
    }

    /** The object. Checks that one is owned */
    [[nodiscard]] ObjectType* operator->() const
    {
        ENGINE_CHECKF(IsValid(), "An empty TSharedPtr was dereferenced.");
        return Pointer.get();
    }

    /** True when no object is owned */
    [[nodiscard]] bool operator==(decltype(nullptr)) const { return Pointer == nullptr; }

    /** True when both point to the same object */
    template <typename OtherType>
    [[nodiscard]] bool operator==(const TSharedPtr<OtherType>& Other) const
    {
        return Get() == Other.Get();
    }

private:
    // Converting constructors, TWeakPtr and MakeShared read or build the inner pointer
    template <typename OtherType>
    friend class TSharedPtr;
    template <typename OtherType>
    friend class TWeakPtr;
    template <typename OtherType, typename... ArgTypes>
    friend TSharedPtr<OtherType> MakeShared(ArgTypes&&... Arguments);

    /** Constructor */
    explicit TSharedPtr(std::shared_ptr<ObjectType> InPointer)
        : Pointer(MoveTemp(InPointer))
    {
    }

private: // Variables
    /** The shared object */
    std::shared_ptr<ObjectType> Pointer;
};

// A reference to an object that TSharedPtrs own. It does not keep the object alive;
// Pin() returns an owner when the object still exists
//
//     TWeakPtr<FTexture> Cached = Texture;
//     if (TSharedPtr<FTexture> Alive = Cached.Pin()) { ... }
template <typename ObjectType>
class TWeakPtr final
{
public: // Functions
    /** Constructor */
    TWeakPtr() = default;

    /** Constructor. Observes the object of Shared */
    template <typename OtherType>
        requires std::convertible_to<OtherType*, ObjectType*>
    TWeakPtr(const TSharedPtr<OtherType>& Shared)
        : Pointer(Shared.Pointer)
    {
    }

    /** An owner of the object, or an empty pointer when the object is destroyed */
    [[nodiscard]] TSharedPtr<ObjectType> Pin() const { return TSharedPtr<ObjectType>(Pointer.lock()); }

    /** True while the object exists */
    [[nodiscard]] bool IsValid() const { return !Pointer.expired(); }

    /** Stops observing the object */
    void Reset() { Pointer.reset(); }

private: // Variables
    /** The observed object */
    std::weak_ptr<ObjectType> Pointer;
};

/** Creates an object on the heap from Arguments, owned by a new TSharedPtr */
template <typename ObjectType, typename... ArgTypes>
[[nodiscard]] TSharedPtr<ObjectType> MakeShared(ArgTypes&&... Arguments)
{
    return TSharedPtr<ObjectType>(std::make_shared<ObjectType>(Forward<ArgTypes>(Arguments)...));
}
