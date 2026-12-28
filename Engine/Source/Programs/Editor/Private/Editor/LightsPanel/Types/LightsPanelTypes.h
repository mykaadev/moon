#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "World/Types/FEntity.h"

// The lights of one kind, as a table
struct FLightsTableView final
{
    /** The kind, such as "Lamps" */
    FStringView Title;

    /** The table's id */
    FStringView Id;

    /** A property that the table leaves out; the Details panel has it */
    FStringView HiddenProperty;

    /** The lights, by name */
    TArray<FPropertyTableRow> Rows;

    /** The entity of each row */
    TArray<FEntity> Entities;
};

// What the Lights panel shows
struct FLightsView final
{
    /** The kinds that have lights */
    TArray<FLightsTableView> Tables;

    /** How many lights there are, such as "12 lights, 2 off"; empty without lights */
    FString Summary;
};
