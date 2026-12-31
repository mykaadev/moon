#include "Editor/LightsPanel/Libraries/LLightsLibrary.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Common/Libraries/LEntityEditsLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CSpotLightComponent.h"
#include "World/Objects/MWorld.h"

FLightsView LLightsLibrary::GetView(const FLightsData& Data, MEditor& Editor)
{
    FLightsTableView Sun;
    Sun.Title = "Sun";
    Sun.Id = "Lights.Sun";
    Sun.HiddenProperty = "Shadows";
    AddLights<CDirectionalLightComponent>(Sun, Editor);
    FLightsTableView Sky;
    Sky.Title = "Sky";
    Sky.Id = "Lights.Sky";
    AddLights<CSkyLightComponent>(Sky, Editor);
    FLightsTableView Lamps;
    Lamps.Title = "Lamps";
    Lamps.Id = "Lights.Lamps";
    AddLights<CPointLightComponent>(Lamps, Editor);
    AddLights<CSpotLightComponent>(Lamps, Editor);

    FLightsView View;
    int32 Count = 0;
    int32 Off = 0;
    for (FLightsTableView* const Table : {&Sun, &Sky, &Lamps})
    {
        Finish(*Table, Data.Search, Count, Off);
        if (!Table->Rows.IsEmpty())
        {
            View.Tables.Add(MoveTemp(*Table));
        }
    }
    if (Count > 0)
    {
        View.Summary = FString::Format("{} {}", Count, Count == 1 ? "light" : "lights");
        View.Summary += Off > 0 ? FString::Format(", {} off", Off) : FString();
    }
    return View;
}

template <typename ComponentType>
void LLightsLibrary::AddLights(FLightsTableView& Table, MEditor& Editor)
{
    Editor.GetShownWorld().Each<ComponentType>([&Table, &Editor](FEntity Entity, const ComponentType& Light)
    {
        // Made by another entity, which holds its values
        if (Entity.HasComponent<CGeneratedComponent>())
        {
            return;
        }
        FPropertyTableRow Row;
        Row.Name = FString(Entity.GetName());
        Row.Icon = LEntityIconsLibrary::GetIcon(Editor, Entity);
        Row.Color = LEntityIconsLibrary::GetColor(Editor, Entity);
        Row.Struct = &LReflectionLibrary::GetStruct<ComponentType>();
        Row.Object = const_cast<ComponentType*>(&Light);
        Row.bSelected = Editor.IsSelected(Entity);
        Row.bOn = Entity.IsActiveSelf();
        Table.Rows.Add(MoveTemp(Row));
        Table.Entities.Add(Entity);
    });
}

void LLightsLibrary::Finish(FLightsTableView& Table, FStringView Search, int32& Count, int32& Off)
{
    TArray<int32> Order;
    Count += Table.Rows.Num();
    for (int32 Index = 0; Index < Table.Rows.Num(); ++Index)
    {
        Off += Table.Rows[Index].bOn.Get(true) ? 0 : 1;
        if (LTextSearchLibrary::Matches(Search, {Table.Rows[Index].Name}))
        {
            Order.Add(Index);
        }
    }
    Order.Sort([&Table](int32 A, int32 B)
    {
        const FString& First = Table.Rows[A].Name;
        const FString& Second = Table.Rows[B].Name;
        return First != Second ? First < Second : Table.Entities[A].GetNumber() < Table.Entities[B].GetNumber();
    });
    TArray<FPropertyTableRow> Rows;
    TArray<FEntity> Entities;
    for (const int32 Index : Order)
    {
        Rows.Add(MoveTemp(Table.Rows[Index]));
        Entities.Add(Table.Entities[Index]);
    }
    Table.Rows = MoveTemp(Rows);
    Table.Entities = MoveTemp(Entities);
}

void LLightsLibrary::RecordEdit(FLightsData& Data, MEditor& Editor, const FLightsTableView& Table, int32 Index, const FPropertyEdit& Edit)
{
    const FString& Component = Table.Rows[Index].Struct->DisplayName;
    FEntityChange Change;
    Change.Path = FString::Format("{}.{}", Component, Edit.Path);
    Change.bReset = Edit.bReset;
    LEntityEditsLibrary::Record(Data.Edit, Editor, Table.Entities[Index], {}, FString::Format("Edit {}", Component), MoveTemp(Change));
}

void LLightsLibrary::Run(MEditor& Editor, const FLightsTableView& Table, const FPropertyTableEvent& Event)
{
    if (Event.Picked != IndexNone)
    {
        Editor.Select(Table.Entities[Event.Picked]);
    }
    if (Event.Opened != IndexNone)
    {
        (void)Editor.RunCommand("view.focus");
    }
    if (Event.Toggled != IndexNone)
    {
        const FEntity Entity = Table.Entities[Event.Toggled];
        LEntityEditsLibrary::SetActive(Editor, Entity, !Entity.IsActiveSelf());
    }
}
