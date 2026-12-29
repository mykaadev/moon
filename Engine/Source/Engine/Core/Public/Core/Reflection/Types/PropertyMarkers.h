#pragma once

// The markers that make members and types visible to the engine's reflection; the build reads them

#include "Core/Strings/Types/FName.h"
#include "Core/Strings/Types/FStringView.h"
#include "Core/Types/CoreTypes.h"

/** Makes a member visible to reflection; without specifiers it is saved but not shown */
#define MPROPERTY(...)

/** Gives a type specifiers, such as DisplayName("Health") */
#define MSTRUCT(...)

// What a specifier of MPROPERTY or MSTRUCT says
enum class EPropertySpecifier : uint8
{
    EditAnywhere,    // shown and edited in the editor
    VisibleAnywhere, // shown in the editor, read-only
    Transient,       // never saved
    SaveGame,        // saved only to save games
    Setting,         // a setting: files, the command line and the console change it
    Cheat,           // a setting that Shipping builds keep at its default
    ReadAtStart,     // a setting read once, at start
    Preference,      // a setting that is a person's own choice
    Category,        // the group the property shows under
    DisplayName,     // the name shown in place of the member's or the type's own
    Tooltip,         // the text shown when the mouse rests on it
    Redirect,        // the member's previous name, for old files
    AssetType,       // the type of asset an asset id may hold
    EditCondition,   // the sibling bool or enum value that shows the property in the editor
    Units,           // the unit a number is in, shown next to it
    MeshPartOf,      // the sibling asset id whose mesh's parts a string names
    Options,         // the list that a string is picked from
    Suggestions,     // the list that helps to type a string
    MultiLine,       // a string whose field shows several lines
    Outline,         // a list of 2D points that has handles in the viewport
    Localized,       // the category of the words for players that a string holds
    ClampMin,        // the smallest value the editor and a setting accept
    ClampMax,        // the largest value the editor and a setting accept
    Kind,            // the base of a kind, whose types the build finds
    AutoId,          // a string that tools fill with a new id
    Advanced,        // kept behind the editor's More button until it is changed
    Shows,           // the property whose value stands for the whole type where people pick one
};

// One specifier of MPROPERTY or MSTRUCT, with its text or number
struct FPropertySpecifier final
{
    constexpr explicit FPropertySpecifier(EPropertySpecifier InKind, FStringView InText = FStringView(), float InNumber = 0.0f)
        : Kind(InKind)
        , Text(InText)
        , Number(InNumber)
    {
    }

    /** What it says */
    EPropertySpecifier Kind;

    /** Its text, in static storage */
    FStringView Text;

    /** Its number, for a limit */
    float Number;
};

// The specifiers that MPROPERTY and MSTRUCT take; the build's tables name them here
struct FPropertySpecifiers final
{
public: // Variables
    /** Shown and edited in the editor */
    static constexpr FPropertySpecifier EditAnywhere = FPropertySpecifier(EPropertySpecifier::EditAnywhere);

    /** Shown in the editor, read-only */
    static constexpr FPropertySpecifier VisibleAnywhere = FPropertySpecifier(EPropertySpecifier::VisibleAnywhere);

    /** Never saved */
    static constexpr FPropertySpecifier Transient = FPropertySpecifier(EPropertySpecifier::Transient);

    /** Saved only to save games */
    static constexpr FPropertySpecifier SaveGame = FPropertySpecifier(EPropertySpecifier::SaveGame);

    /** A setting of a settings struct */
    static constexpr FPropertySpecifier Setting = FPropertySpecifier(EPropertySpecifier::Setting);

    /** A setting that is a cheat */
    static constexpr FPropertySpecifier Cheat = FPropertySpecifier(EPropertySpecifier::Cheat);

    /** A setting read once, at start */
    static constexpr FPropertySpecifier ReadAtStart = FPropertySpecifier(EPropertySpecifier::ReadAtStart);

    /** A setting that is a person's own choice, saved in the user's file */
    static constexpr FPropertySpecifier Preference = FPropertySpecifier(EPropertySpecifier::Preference);

    /** For a string: tools fill it with an id that no other element of its list has, and keep that when the element moves */
    static constexpr FPropertySpecifier AutoId = FPropertySpecifier(EPropertySpecifier::AutoId);

    /** Rarely needed: the editor keeps it behind a More button while it has its default, and always finds it in a search */
    static constexpr FPropertySpecifier Advanced = FPropertySpecifier(EPropertySpecifier::Advanced);

    /** For a struct that others derive from: a TAnyOf of it holds any of them, and the build registers each one it finds */
    static constexpr FPropertySpecifier Kind = FPropertySpecifier(EPropertySpecifier::Kind);

public: // Functions
    /** The group the property shows under in the editor */
    static constexpr FPropertySpecifier Category(FStringView Name) { return FPropertySpecifier(EPropertySpecifier::Category, Name); }

    /** The name the editor shows, in place of the member's or the type's own */
    static constexpr FPropertySpecifier DisplayName(FStringView Name) { return FPropertySpecifier(EPropertySpecifier::DisplayName, Name); }

    /** The text that shows when the mouse rests on the property or type */
    static constexpr FPropertySpecifier Tooltip(FStringView Text) { return FPropertySpecifier(EPropertySpecifier::Tooltip, Text); }

    /** The previous name of the member, or of a type of a kind, so files that use it still load */
    static constexpr FPropertySpecifier Redirect(FStringView OldName) { return FPropertySpecifier(EPropertySpecifier::Redirect, OldName); }

    /** For a type of a kind that only holds a value of another kind, in the property Name: tools show that value in its place, and offer its types to pick */
    static constexpr FPropertySpecifier Shows(FStringView Name) { return FPropertySpecifier(EPropertySpecifier::Shows, Name); }

    /** The type of asset an asset id may hold; the editor offers only those */
    static constexpr FPropertySpecifier AssetType(FName Type) { return FPropertySpecifier(EPropertySpecifier::AssetType, Type.GetText()); }

    /** Shows the property in the editor only when a sibling has a given value */
    static constexpr FPropertySpecifier EditCondition(FStringView Condition) { return FPropertySpecifier(EPropertySpecifier::EditCondition, Condition); }

    /** The unit a number is in, such as Units("cm"); the editor shows it next to the value */
    static constexpr FPropertySpecifier Units(FStringView Name) { return FPropertySpecifier(EPropertySpecifier::Units, Name); }

    /** For a mesh part name, the sibling asset id that holds the mesh */
    static constexpr FPropertySpecifier MeshPartOf(FStringView MeshProperty) { return FPropertySpecifier(EPropertySpecifier::MeshPartOf, MeshProperty); }

    /** For a string that people pick from a list, such as Options("EntityProperties"): an editor module registers what the list has under that name */
    static constexpr FPropertySpecifier Options(FStringView List) { return FPropertySpecifier(EPropertySpecifier::Options, List); }

    /** For a string that people type, with a menu of texts to take instead: a list as Options has it, such as Suggestions("InputActions"), or what
     * a property has on the entities of the world, such as Suggestions("Collider3D.Layer") */
    static constexpr FPropertySpecifier Suggestions(FStringView List) { return FPropertySpecifier(EPropertySpecifier::Suggestions, List); }

    /** For a string with several lines, such as code: its field is as tall as the text */
    static constexpr FPropertySpecifier MultiLine = FPropertySpecifier(EPropertySpecifier::MultiLine);

    /** For a TArray<FVector2>, the corners around an area on the scene's 2D plane, from the entity and turned with it: the viewport has handles to
     * move, add and delete them */
    static constexpr FPropertySpecifier Outline = FPropertySpecifier(EPropertySpecifier::Outline);

    /** For a text or a list of texts that players read, such as Localized("Items.Names"): languages translate it, under that category */
    static constexpr FPropertySpecifier Localized(FStringView Category) { return FPropertySpecifier(EPropertySpecifier::Localized, Category); }

    /** The smallest value the editor and a setting accept */
    static constexpr FPropertySpecifier ClampMin(float Value) { return FPropertySpecifier(EPropertySpecifier::ClampMin, FStringView(), Value); }

    /** The largest value the editor and a setting accept */
    static constexpr FPropertySpecifier ClampMax(float Value) { return FPropertySpecifier(EPropertySpecifier::ClampMax, FStringView(), Value); }
};
