#pragma once

#include "Core/Modules/Registries/MRegistry.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// The types that modules add to kinds, which a TAnyOf property then offers and files name
class MKindRegistry final : public MRegistry
{
public: // Functions
    MKindRegistry() = default;

    /** Takes the types back from their kinds */
    ~MKindRegistry() override;

    MKindRegistry(const MKindRegistry&) = delete;
    MKindRegistry& operator=(const MKindRegistry&) = delete;

    /** Adds Type to the kind of BaseType; files hold Name, and may still hold a name of OldNames */
    template <typename BaseType, typename Type>
    void Register(FName Name, const TArray<FName>& OldNames = TArray<FName>())
    {
        static_assert(TIsDerivedFrom<Type, BaseType> && !std::is_same_v<Type, BaseType>, "A type of a kind derives from the kind's struct.");
        static_assert(std::is_copy_constructible_v<Type>, "A type of a kind can be copied.");
        static_assert(std::is_default_constructible_v<Type>, "A type of a kind needs a constructor without arguments.");
        Add(LReflectionLibrary::GetKindStorage<BaseType>(), LReflectionLibrary::GetKindType<BaseType, Type>(), Name, OldNames);
    }

    /** Adds Type to the kind of BaseType unless it is abstract; the build calls this for each struct that a module's headers
     * derive from an MSTRUCT(Kind) */
    template <typename BaseType, typename Type>
    void RegisterFound(FName Name, const TArray<FName>& OldNames = TArray<FName>())
    {
        if constexpr (!std::is_abstract_v<Type>)
        {
            Register<BaseType, Type>(Name, OldNames);
        }
    }

    /** Every type that was added, once for each kind, in the order they were registered */
    [[nodiscard]] TArray<const FStructInfo*> GetStructs() const;

private: // Functions
    /** Adds Type to Kind after checks of its names and properties */
    void Add(FKindInfo& Kind, const FKindType& Type, FName Name, const TArray<FName>& OldNames);

    /** Checks that Kind has no type that is or was named Name */
    void CheckName(const FKindInfo& Kind, FName Name) const;

private: // Variables
    /** A type that this registry added */
    struct FAdded final
    {
        /** The kind */
        FKindInfo* Kind = nullptr;

        /** The type */
        const FStructInfo* Struct = nullptr;

        /** Its names, the present one first */
        TArray<FString> Names;

        /** The module that added it */
        FString Module;
    };

    /** The types, in the order they were registered */
    TArray<FAdded> Added;
};
