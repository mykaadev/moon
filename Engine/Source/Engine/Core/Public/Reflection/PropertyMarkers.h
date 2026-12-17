#pragma once

// The markers that make members and types visible to the engine's reflection: tools show
// them, and saving writes them. A marker is a list of specifiers:
//
//     struct MSTRUCT(DisplayName("Health")) FHealthComponent
//     {
//         MPROPERTY(EditAnywhere, Category("Health"), ClampMin(0.0f))
//         float Health = 100.0f;
//
//         MPROPERTY(EditAnywhere)
//         bool bRegenerates = false;
//
//         MPROPERTY(EditAnywhere, EditCondition("bRegenerates"), Units("s"))
//         float RegenerateDelay = 3.0f;
//
//         MPROPERTY(VisibleAnywhere, Transient)
//         float TimeSinceLastHit = 0.0f;
//
//         float CachedRatio = 0.0f; // no marker: invisible to the engine
//     };
//
// Each specifier becomes one C++26 annotation, which reflection reads at compile time; there
// is no generated code. A compiler without reflection, such as an IDE's code model, reads the
// markers as nothing, so the headers still parse there.

#include "CoreTypes.h"
#include "Strings/FName.h"

// 1 when this compiler reads the markers: GCC with -freflection. IDE code models that know
// the language feature but not GCC's library see plain markers
#if defined(__cpp_impl_reflection) && !defined(__clang__)
    #define ENGINE_WITH_REFLECTION 1
#else
    #define ENGINE_WITH_REFLECTION 0
#endif

#if ENGINE_WITH_REFLECTION
    #include <meta>
    #include <source_location>
    #include <string_view>

// The specifiers that MPROPERTY and MSTRUCT take. Their names are looked up here, so they
// never collide with names in gameplay code
struct FPropertySpecifiers final
{
public:
    /** Marks a member as a property; every MPROPERTY carries it */
    struct FProperty final
    {
    };

    /** Shown and edited in the editor */
    struct FEditAnywhere final
    {
    };

    /** Shown in the editor, read-only */
    struct FVisibleAnywhere final
    {
    };

    /** Never saved */
    struct FTransient final
    {
    };

    /** Saved only to save games */
    struct FSaveGame final
    {
    };

    /** A setting of a settings struct: files, the command line and the console change it */
    struct FSetting final
    {
    };

    /** A setting that is a cheat: Shipping builds keep its default */
    struct FCheat final
    {
    };

    /** A setting read once, at start: the console cannot change it */
    struct FReadAtStart final
    {
    };

    /** What a text specifier says */
    enum class ETextType : uint8
    {
        Category,    // the group the property shows under
        DisplayName, // the name shown in place of the member's or the type's own
        Tooltip,     // the text shown when the mouse rests on it
        Redirect,    // the member's previous name, for old files
        AssetType,   // the type of asset an asset id may hold, by the name .meta files write
        EditCondition, // the sibling bool or enum value that shows the property in the editor
        Units,       // the unit a number is in, shown next to it
        MeshPartOf,  // the sibling asset id whose mesh's parts a string names
    };

    /** A text specifier */
    struct FText final
    {
        /** What it says */
        ETextType Type = ETextType::Category;

        /** The text, in static storage */
        const char* Value = "";
    };

    /** A limit on a number */
    struct FLimit final
    {
        /** True for ClampMax, false for ClampMin */
        bool bMax = false;

        /** The limit */
        float Value = 0.0f;
    };

public: // Variables
    /** Marks a member as a property */
    static constexpr FProperty Property = FProperty();

    /** Shown and edited in the editor */
    static constexpr FEditAnywhere EditAnywhere = FEditAnywhere();

    /** Shown in the editor, read-only */
    static constexpr FVisibleAnywhere VisibleAnywhere = FVisibleAnywhere();

    /** Never saved */
    static constexpr FTransient Transient = FTransient();

    /** Saved only to save games */
    static constexpr FSaveGame SaveGame = FSaveGame();

    /** A setting of a settings struct */
    static constexpr FSetting Setting = FSetting();

    /** A setting that is a cheat */
    static constexpr FCheat Cheat = FCheat();

    /** A setting read once, at start */
    static constexpr FReadAtStart ReadAtStart = FReadAtStart();

public: // Functions
    /** The group the property shows under in the editor */
    static consteval FText Category(const char* Name) { return MakeText(ETextType::Category, Name); }

    /** The name the editor shows, in place of the member's or the type's own */
    static consteval FText DisplayName(const char* Name) { return MakeText(ETextType::DisplayName, Name); }

    /** The text that shows when the mouse rests on the property */
    static consteval FText Tooltip(const char* Text) { return MakeText(ETextType::Tooltip, Text); }

    /** The member's previous name, so files that use it still load */
    static consteval FText Redirect(const char* OldName) { return MakeText(ETextType::Redirect, OldName); }

    /** The type of asset an asset id may hold, such as AssetType(FAssetsAssetTypes::Texture); the editor offers only those */
    static consteval FText AssetType(FName Type)
    {
        return FText(ETextType::AssetType, std::define_static_string(std::string_view(Type.GetText().GetData(), Type.GetText().Len())));
    }

    /** Shows the property in the editor only when a sibling has a value: "bHasShadow", "!bHasShadow", or "Shape == Box | Sphere" */
    static consteval FText EditCondition(const char* Condition) { return MakeText(ETextType::EditCondition, Condition); }

    /** The unit a number is in, such as Units("cm"); the editor shows it next to the value */
    static consteval FText Units(const char* Name) { return MakeText(ETextType::Units, Name); }

    /** For a string that names a part of a mesh, such as MeshPartOf("Mesh"): the sibling asset id that holds the mesh; the editor offers its parts */
    static consteval FText MeshPartOf(const char* MeshProperty) { return MakeText(ETextType::MeshPartOf, MeshProperty); }

    /** The smallest value the editor accepts */
    static consteval FLimit ClampMin(float Value) { return FLimit(false, Value); }

    /** The largest value the editor accepts */
    static consteval FLimit ClampMax(float Value) { return FLimit(true, Value); }

private: // Functions
    /** A text specifier of Type, with Value copied to static storage */
    static consteval FText MakeText(ETextType Type, const char* Value) { return FText(Type, std::define_static_string(std::string_view(Value))); }
};

    // One annotation per specifier, each looked up in FPropertySpecifiers
    #define ENGINE_REFLECTION_SPECIFIER(Specifier) = ::FPropertySpecifiers::Specifier
    #define ENGINE_REFLECTION_PARENS ()
    #define ENGINE_REFLECTION_EXPAND(...) ENGINE_REFLECTION_EXPAND3(ENGINE_REFLECTION_EXPAND3(ENGINE_REFLECTION_EXPAND3(__VA_ARGS__)))
    #define ENGINE_REFLECTION_EXPAND3(...) ENGINE_REFLECTION_EXPAND2(ENGINE_REFLECTION_EXPAND2(ENGINE_REFLECTION_EXPAND2(__VA_ARGS__)))
    #define ENGINE_REFLECTION_EXPAND2(...) ENGINE_REFLECTION_EXPAND1(ENGINE_REFLECTION_EXPAND1(ENGINE_REFLECTION_EXPAND1(__VA_ARGS__)))
    #define ENGINE_REFLECTION_EXPAND1(...) __VA_ARGS__
    #define ENGINE_REFLECTION_EACH(First, ...) ENGINE_REFLECTION_SPECIFIER(First) __VA_OPT__(, ENGINE_REFLECTION_AGAIN ENGINE_REFLECTION_PARENS(__VA_ARGS__))
    #define ENGINE_REFLECTION_AGAIN() ENGINE_REFLECTION_EACH

    /** Makes a member visible to reflection, with specifiers such as EditAnywhere, Category("Health") or ClampMin(0.0f). Without specifiers, the member is saved but not shown */
    #define MPROPERTY(...) [[ENGINE_REFLECTION_EXPAND(ENGINE_REFLECTION_EACH(Property __VA_OPT__(, ) __VA_ARGS__))]]

    /** Gives a type specifiers, such as DisplayName("Health"); written between struct and the type's name */
    #define MSTRUCT(...) __VA_OPT__([[ENGINE_REFLECTION_EXPAND(ENGINE_REFLECTION_EACH(__VA_ARGS__))]])
#else
    #define MPROPERTY(...)
    #define MSTRUCT(...)
#endif
