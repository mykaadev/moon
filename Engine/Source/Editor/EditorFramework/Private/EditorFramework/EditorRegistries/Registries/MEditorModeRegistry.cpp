#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"

TArray<const FEditorModeDesc*> MEditorModeRegistry::GetOrdered() const
{
    TArray<const FEditorModeDesc*> Modes;
    for (const FEditorModeDesc& Desc : GetAll())
    {
        Modes.Add(&Desc);
    }
    Modes.StableSort([](const FEditorModeDesc* Left, const FEditorModeDesc* Right)
    {
        return Left->Order < Right->Order;
    });
    return Modes;
}
