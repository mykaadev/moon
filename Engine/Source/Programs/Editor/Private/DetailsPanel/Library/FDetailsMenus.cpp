#include "DetailsPanel/Library/FDetails.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/MComponentRegistry.h"
#include "DetailsPanel/Library/FDetailsSteps.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Platform/Library/FPlatformShell.h"
#include "Reflection/Library/FPropertyText.h"
#include "UI/Widgets/SUI.h"

TArray<FMenuItem> FDetails::BuildAddMenu(MEditor& Editor)
{
    // The components the entity does not have yet, then every behavior, which an entity can have more than one of; never scene settings
    const MEntity Entity = Editor.GetSelection();
    TArray<FMenuItem> Items;
    for (const bool bBehaviors : {false, true})
    {
        bool bSectionAdded = false;
        for (const FComponentType& Type : Editor.GetApplication().GetComponentTypes().GetTypes())
        {
            if (Type.bBehavior != bBehaviors || (!Type.bBehavior && Type.Find(Entity) != nullptr) || Type.bSceneSettings)
            {
                continue;
            }
            if (!bSectionAdded)
            {
                Items.Add(FMenus::Section(bBehaviors ? "Behaviors" : "Components"));
                bSectionAdded = true;
            }
            Items.Add(FMenus::Action(Type.Struct->DisplayName, EDetailsAction::AddComponent, false, true, Type.Struct->DisplayName));
        }
    }
    return Items;
}

bool FDetails::TakePropertyMenuRequest(FDetailsData& Data)
{
    const bool bOpen = Data.bOpenPropertyMenu;
    Data.bOpenPropertyMenu = false;
    return bOpen;
}

TArray<FMenuItem> FDetails::BuildPropertyMenu(const FDetailsData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor);
    if (Target.IsError())
    {
        Items.Add(FMenus::Note(Target.GetError().Message));
        return Items;
    }
    const FPropertyInfo& Property = *Target->Property;
    const bool bStruct = Property.Kind == EPropertyKind::Struct;
    const FString KindName = bStruct
        ? Property.Struct->DisplayName
        : (Property.Kind == EPropertyKind::Enum ? Property.Enum->Name
                                                : FString(FReflection::GetKindName(Property.Kind)));
    Items.Add(FMenus::Header(FString::Format("{} \xC2\xB7 {}", Data.ContextPath, KindName)));

    const FString Reference = FWorldCommands::GetReference(Data.ContextEntity);
    Items.Add(FDetailsSteps::GetResetItem(Editor, *Target, Data.ContextPath, Reference));
    if (!bStruct)
    {
        FDetailsSteps::AddValueItems(Items, Editor, Property, Data.ContextPath, Reference);
    }
    Items.Add(FMenus::Separator());
    FDetailsSteps::AddSourceItems(Items, Property);
    Items.Add(FMenus::Separator());
    Items.Add(FDetailsSteps::GetPrefabItem(Data, Editor, *Target, Reference));
    FMenus::AddExtensions(
        Items, Editor, "Details.Property", MCommandArguments().Set("entity", Reference).Set("path", Data.ContextPath));
    return Items;
}

FRunResult FDetails::RunMenuItem(FDetailsData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Kind != EMenuItemKind::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    switch (static_cast<EDetailsAction>(Item.Action))
    {
    case EDetailsAction::AddComponent:
        FDetailsSteps::AddOrRemove(Editor, Editor.GetSelection(), Item.Value, true);
        break;
    case EDetailsAction::CopyValue:
        if (const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor); Target.IsOk())
        {
            SUI::CopyToClipboard(FPropertyText::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object)));
        }
        break;
    case EDetailsAction::CopyPath:
        SUI::CopyToClipboard(Data.ContextPath);
        break;
    case EDetailsAction::ShowSource:
        if (const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor); Target.IsOk())
        {
            const FPropertyInfo& Property = *Target->Property;
            if (const TResult<void> Opened = FPlatformShell::OpenFile(Property.SourceFile); Opened.IsError())
            {
                return {.Message = Opened.GetError().Message, .Kind = EUINotify::Warning};
            }
            return {.Message = FString::Format("{} is declared at line {} of {}.", Property.Name, Property.SourceLine,
                        FPath::GetFileName(Property.SourceFile)),
                .Kind = EUINotify::Info};
        }
        break;
    }
    return {};
}
