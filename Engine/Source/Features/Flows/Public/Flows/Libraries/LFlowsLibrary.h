#pragma once

#include "Flows/Types/FFlow.h"
#include "World/Graphs/Libraries/LGraphKindsLibrary.h"

// Makes a struct that derives from FFlow a type of asset, and reads flows
class LFlowsLibrary final
{
public: // Functions
    LFlowsLibrary() = delete;

    /** Registers FlowType, a struct that derives from FFlow and from nothing else, such as FDialogue. Look has the icon and the color.
     * Its assets go wherever a Flow does, and it has the tools of flows */
    template <typename FlowType>
    static void Register(MRegistries& Registries, FAssetTypeDesc Look = FAssetTypeDesc())
    {
        static_assert(TIsDerivedFrom<FlowType, FFlow>, "A type of flow derives from FFlow.");
        const FlowType Made;
        ENGINE_CHECKF(static_cast<const void*>(&Made) == static_cast<const void*>(static_cast<const FFlow*>(&Made)), "FFlow is the first base of a type of flow.");
        if constexpr (!std::is_same_v<FlowType, FFlow>)
        {
            Look.Base = FName("Flow");
        }
        LGraphKindsLibrary::Register<FlowType>(Registries, MoveTemp(Look));
    }

    /** The flow that the asset Id holds, also one of a type that derives from FFlow; null when it cannot be read */
    [[nodiscard]] static const FFlow* Find(class SDataLibrarySubsystem& Files, const class MAssetRegistry& Assets, FAssetId Id);
};
