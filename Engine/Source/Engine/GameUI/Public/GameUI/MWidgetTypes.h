#pragma once

#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"
#include "GameUI/Data/FWidgetObject.h"
#include "GameUI/MWidget.h"
#include "Modules/MRegistry.h"

// The classes of widgets that games draw themselves; a module adds its own in Register
class MWidgetTypes final : public MRegistry
{
public: // Functions
    /** Adds WidgetType, a class that derives from MWidget, under its name without the M; checks that the name is new */
    template <typename WidgetType>
    void Register()
    {
        static_assert(TIsDerivedFrom<WidgetType, MWidget>, "Register takes a class that derives from MWidget.");
        Add(FReflection::GetStruct<WidgetType>(), &MakeObject<WidgetType>);
    }

    /** The names of the classes, in the order they were registered */
    [[nodiscard]] TArray<FString> GetNames() const;

    /** A new widget of the class Name, or one without an object when no module has it */
    [[nodiscard]] FWidgetObject Make(FStringView Name) const;

    /** The description of the class Name, or null when no module has it */
    [[nodiscard]] const FStructInfo* FindStruct(FStringView Name) const;

    /** The descriptions of the classes, in the order they were registered */
    [[nodiscard]] TArray<const FStructInfo*> GetStructs() const;

private: // Types
    /** One class of widgets */
    struct FWidgetType final
    {
        /** The name that files give */
        FString Name;

        /** The module that registered it */
        FString Module;

        /** Its description */
        const FStructInfo* Struct = nullptr;

        /** Makes a widget of the class */
        FWidgetObject (*Make)() = nullptr;
    };

private: // Functions
    /** Adds the class that Struct describes, which Make makes a widget of */
    void Add(const FStructInfo& Struct, FWidgetObject (*Make)());

    /** The registered class Name, or null */
    [[nodiscard]] const FWidgetType* FindType(FStringView Name) const;

    /** A new widget of WidgetType with its default values */
    template <typename WidgetType>
    [[nodiscard]] static FWidgetObject MakeObject()
    {
        const TSharedPtr<WidgetType> Widget = MakeShared<WidgetType>();
        FWidgetObject Object;
        Object.Widget = Widget;
        Object.Object = Widget.Get();
        Object.Struct = &FReflection::GetStruct<WidgetType>();
        Object.Make = &MakeObject<WidgetType>;
        return Object;
    }

private: // Variables
    /** The classes, in the order they were registered */
    TArray<FWidgetType> Types;
};
