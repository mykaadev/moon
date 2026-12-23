#include "LightsPanel/Library/FLights.h"

#include "Common/Library/FEntityEdits.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Reflection/Library/FReflection.h"
#include "Strings/Library/FTextSearch.h"

FLightsView FLights::GetView(const FLightsData& Data, MEditor& Editor)
{
    FLightsTableView Sun;
    Sun.Title = "Sun";
    Sun.Id = "Lights.Sun";
    Sun.HiddenProperty = "Shadows";
    AddLights<FDirectionalLightComponent>(Sun, Editor);
    FLightsTableView Sky;
    Sky.Title = "Sky";
    Sky.Id = "Lights.Sky";
    AddLights<FSkyLightComponent>(Sky, Editor);
    FLightsTableView Lamps;
    Lamps.Title = "Lamps";
    Lamps.Id = "Lights.Lamps";
    AddLights<FPointLightComponent>(Lamps, Editor);
    AddLights<FSpotLightComponent>(Lamps, Editor);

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
    View.Summary = FString::Format("{} {}, {} off", Count, Count == 1 ? "light" : "lights", Off);
    return View;
}

template <typename ComponentType>
void FLights::AddLights(FLightsTableView& Table, MEditor& Editor)
{
    Editor.GetShownWorld().Each<ComponentType>([&Table, &Editor](MEntity Entity, const ComponentType& Light)
    {
        // Made by another entity, which holds its values
        if (Entity.HasComponent<FGeneratedComponent>())
        {
            return;
        }
        FPropertyTableRow Row;
        Row.Name = FString(Entity.GetName());
        Row.Icon = FEntityIcons::GetIcon(Entity);
        Row.Color = FEntityIcons::GetColor(Entity);
        Row.Struct = &FReflection::GetStruct<ComponentType>();
        Row.Object = const_cast<ComponentType*>(&Light);
        Row.bSelected = Editor.IsSelected(Entity);
        Row.bOn = Entity.IsActiveSelf();
        Table.Rows.Add(MoveTemp(Row));
        Table.Entities.Add(Entity);
    });
}

void FLights::Finish(FLightsTableView& Table, FStringView Search, int32& Count, int32& Off)
{
    TArray<int32> Order;
    Count += Table.Rows.Num();
    for (int32 Index = 0; Index < Table.Rows.Num(); ++Index)
    {
        Off += Table.Rows[Index].bOn.Get(true) ? 0 : 1;
        if (FTextSearch::Matches(Search, {Table.Rows[Index].Name}))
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
    TArray<MEntity> Entities;
    for (const int32 Index : Order)
    {
        Rows.Add(MoveTemp(Table.Rows[Index]));
        Entities.Add(Table.Entities[Index]);
    }
    Table.Rows = MoveTemp(Rows);
    Table.Entities = MoveTemp(Entities);
}

void FLights::RecordEdit(FLightsData& Data, MEditor& Editor, const FLightsTableView& Table, int32 Index, const FPropertyEdit& Edit)
{
    const FString& Component = Table.Rows[Index].Struct->DisplayName;
    FEntityChange Change;
    Change.Path = FString::Format("{}.{}", Component, Edit.Path);
    Change.bReset = Edit.bReset;
    FEntityEdits::Record(Data.Edit, Editor, Table.Entities[Index], {}, FString::Format("Edit {}", Component), MoveTemp(Change));
}

void FLights::Run(MEditor& Editor, const FLightsTableView& Table, const FPropertyTableEvent& Event)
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
        const MEntity Entity = Table.Entities[Event.Toggled];
        FEntityEdits::SetActive(Editor, Entity, !Entity.IsActiveSelf());
    }
}
