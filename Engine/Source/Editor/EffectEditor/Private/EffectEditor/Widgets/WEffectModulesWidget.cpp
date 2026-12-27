#include "EffectEditor/Widgets/WEffectModulesWidget.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "EffectEditor/Libraries/LEffectEditorLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

void WEffectModulesWidget::Draw(FEffectEditorData& Data, IEditorContext& Editor, WAssetFieldsWidget& Fields, const FPropertyGridContext& Context)
{
    FParticleEmitter* const Emitter = LEffectEditorLibrary::FindEmitter(Data);
    if (Emitter == nullptr)
    {
        return;
    }
    FPropertyGridContext OfEmitter = Context;
    OfEmitter.HiddenProperties.Add("Modules");
    OfEmitter.HiddenProperties.Add("Look");
    if (Emitter->WaitsForOthers())
    {
        for (const FStringView Property : {"Delay", "Duration", "bLoops"})
        {
            OfEmitter.HiddenProperties.Add(Property);
        }
    }
    const FString Name = Emitter->Name;
    if (Fields.Draw("Emitter", LReflectionLibrary::GetStruct<FParticleEmitter>(), Emitter, OfEmitter))
    {
        LEffectEditorLibrary::RenameSource(Data.Effect, Name, Emitter->Name);
        LEffectEditorLibrary::MarkChanged(Data);
    }

    // A module that waits for another emitter picks it by its name
    FPropertyGridContext OfModules = Context;
    OfModules.GetChoices = [&Data](const FPropertyRowView& Row) -> TOptional<TArray<FString>>
    {
        TArray<FString> Names;
        for (int32 Index = 0; Row.Property != nullptr && Row.Property->Name == "Emitter" && Index < Data.Effect.Emitters.Num(); ++Index)
        {
            if (Index != Data.Emitter)
            {
                Names.Add(Data.Effect.Emitters[Index].Name);
            }
        }
        return Names.IsEmpty() ? TOptional<TArray<FString>>() : TOptional<TArray<FString>>(MoveTemp(Names));
    };
    for (const EParticleGroup Group : {EParticleGroup::Appear, EParticleGroup::Shape, EParticleGroup::Start, EParticleGroup::Forces, EParticleGroup::OverLife, EParticleGroup::Hits})
    {
        DrawGroup(Data, Editor, Fields, OfModules, Group);
    }
    if (Emitter->Look.IsSet() && Fields.Draw(FString::Format("Look: {}", Emitter->Look.GetStruct()->DisplayName), *Emitter->Look.GetStruct(), Emitter->Look.GetAddress(), Context))
    {
        LEffectEditorLibrary::MarkChanged(Data);
    }
}

void WEffectModulesWidget::DrawGroup(FEffectEditorData& Data, IEditorContext& Editor, WAssetFieldsWidget& Fields, const FPropertyGridContext& Context, EParticleGroup Group)
{
    const FStringView GroupName = GetName(Group);
    {
        const MUIIdScope Scope(GroupName);
        LUILibrary::AlignToFields();
        LUILibrary::TextInFont(GroupName, EUIFont::Section, EUITone::Faint);
        LUILibrary::Tooltip(GetTooltip(Group));
        LUILibrary::SameLine();
        LUILibrary::AlignRight(LUILibrary::GetFieldHeight());
        const FString MenuId = FString::Format("EffectEditor.Group{}", static_cast<int32>(Group));
        {
            const MUIDisabledScope Disabled(Data.bReadOnly);
            if (LUILibrary::IconButton(EUIIcon::Plus, FString::Format("Add to {}", GroupName)))
            {
                LUILibrary::OpenPopupMenu(MenuId);
            }
        }
        if (LUILibrary::BeginPopupMenu(MenuId))
        {
            const TArray<FMenuItem> Items = LEffectEditorLibrary::BuildModuleMenu(Group);
            WMenuListWidget::DrawAndRun(Items, [&Data, &Editor](const FMenuItem& Item, const FMenuChoice&) -> TResult<FString>
            {
                LEffectEditorLibrary::RunAction(Data, Editor, Item);
                return FString();
            });
            LUILibrary::EndPopupMenu();
        }
    }

    // Two of one type have a number, so that each folds on its own
    TArray<TAnyOf<FParticleModule>>& Modules = Data.Effect.Emitters[Data.Emitter].Modules;
    TMap<FString, int32> Seen;
    for (int32 Index = 0; Index < Modules.Num(); ++Index)
    {
        FParticleModule* const Module = Modules[Index].Get();
        if (Module == nullptr || Module->GetGroup() != Group)
        {
            continue;
        }
        const FString& Title = Modules[Index].GetStruct()->DisplayName;
        const int32 Number = ++Seen.FindOrAdd(Title);
        const FString Name = Number > 1 ? FString::Format("{} {}", Title, Number) : Title;
        FAssetSectionButtons Buttons;
        Buttons.bOn = Module->bOn;
        if (Fields.DrawPart(Name, Name, *Modules[Index].GetStruct(), Modules[Index].GetAddress(), Context, Buttons))
        {
            Module->bOn = Buttons.bOn;
            LEffectEditorLibrary::MarkChanged(Data);
            if (Buttons.bRemoved)
            {
                Modules.RemoveAt(Index);
                break;
            }
        }
    }
}

FStringView WEffectModulesWidget::GetName(EParticleGroup Group)
{
    switch (Group)
    {
    case EParticleGroup::Appear:   return "When They Appear";
    case EParticleGroup::Shape:    return "Where They Appear";
    case EParticleGroup::Start:    return "At First";
    case EParticleGroup::Forces:   return "Forces";
    case EParticleGroup::OverLife: return "Over Life";
    case EParticleGroup::Hits:     return "What They Hit";
    }
    return "";
}

FStringView WEffectModulesWidget::GetTooltip(EParticleGroup Group)
{
    switch (Group)
    {
    case EParticleGroup::Appear:   return "When particles appear and how many. Without one, none do";
    case EParticleGroup::Shape:    return "Where particles appear. Without one, all do at the middle of the effect";
    case EParticleGroup::Start:    return "What particles are like when they appear";
    case EParticleGroup::Forces:   return "What moves particles";
    case EParticleGroup::OverLife: return "How particles change from when they appear until they go";
    case EParticleGroup::Hits:     return "What particles meet on their way. Without one, they go through everything";
    }
    return "";
}
