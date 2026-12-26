#include "Core/Modules/Types/FTestRegistries.h"

#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"

TUniquePtr<MRegistries> FTestRegistries::MakeWithLinkedModules()
{
    TUniquePtr<MRegistries> Registries = MakeUnique<MRegistries>();
    MModule::RegisterAll(MModule::CreateLinked(), *Registries);
    return Registries;
}

const MRegistries& FTestRegistries::GetLinked()
{
    static const TUniquePtr<MRegistries> Linked = MakeWithLinkedModules();
    return *Linked;
}
