#include "World/Scenes/Libraries/LSceneValuesLibrary.h"

#include "World/Components/CSceneSettingsComponent.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

void LSceneValuesLibrary::Set(MWorld& World, FStringView Name, float Number)
{
    FindOrAdd(World, Name, ESceneValueKind::Number).Number = Number;
}

void LSceneValuesLibrary::Set(MWorld& World, FStringView Name, FColor Color)
{
    FindOrAdd(World, Name, ESceneValueKind::Color).Color = Color;
}

void LSceneValuesLibrary::Set(MWorld& World, FStringView Name, const FVector& Vector)
{
    FindOrAdd(World, Name, ESceneValueKind::Vector).Vector = Vector;
}

TArray<FSceneValue> LSceneValuesLibrary::GetAll(MWorld& World)
{
    const CSceneSettingsComponent* const Scene = LSceneLibrary::FindSettings(World).FindComponent<CSceneSettingsComponent>();
    return Scene != nullptr ? Scene->Values : TArray<FSceneValue>();
}

FSceneValue& LSceneValuesLibrary::FindOrAdd(MWorld& World, FStringView Name, ESceneValueKind Kind)
{
    FEntity Settings = LSceneLibrary::FindSettings(World);
    if (!Settings.IsValid())
    {
        Settings = World.CreateEntity("World Settings");
        Settings.AddComponent<CSceneSettingsComponent>();
    }
    TArray<FSceneValue>& Values = Settings.EditComponent<CSceneSettingsComponent>().Values;
    FSceneValue* Value = Values.FindByPredicate([Name](const FSceneValue& Each) { return Each.Name == Name; });
    if (Value == nullptr)
    {
        Value = &Values.Emplace();
        Value->Name = FString(Name);
    }
    Value->Kind = Kind;
    return *Value;
}
