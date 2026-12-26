#pragma once

#include "Core/CoreMinimal.h"

// Marks an entity a subsystem or tool made and owns, such as a terrain chunk
struct CGeneratedComponent final
{
    /** Which of its maker's pieces it is, such as a terrain chunk number */
    uint64 Key = 0;
};
