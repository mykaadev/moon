#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Registries/MRegistry.h"
#include "GameUI/Types/FWidgetObject.h"
#include "GameUI/Widgets/WWidget.h"
#include "World/Registries/MComponentRegistry.h"

// The classes of widgets that games draw themselves; a module adds its own in Register
class MWidgetTypeRegistry final : public MRegistry
{
public: // Functions
    /** Adds WidgetType, a class that derives from WWidget, under its name without the M; checks that the name is new */
    template <typename WidgetType>
    void Register()
    {
        static_assert(TIsDerivedFrom<WidgetType, WWidget>, "Register takes a class that derives from WWidget.");
        Add(LReflectionLibrary::GetStruct<WidgetType>(), &MakeObject<WidgetType>);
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
        Object.Struct = &LReflectionLibrary::GetStruct<WidgetType>();
        Object.Make = &MakeObject<WidgetType>;
        return Object;
    }

private: // Variables
    /** The classes, in the order they were registered */
    TArray<FWidgetType> Types;
};
