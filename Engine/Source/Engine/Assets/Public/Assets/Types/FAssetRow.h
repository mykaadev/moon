#pragma once

#include "Core/CoreMinimal.h"

// One asset inside the file of a table: a row
struct FAssetRow final
{
    /** The name people see, such as "Iron" */
    FString Name;

    /** The text that a file of its own would hold: its head and its data */
    FString Text;
};
