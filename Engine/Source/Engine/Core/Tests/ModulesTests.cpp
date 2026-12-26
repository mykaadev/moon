#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Strings/Types/FName.h"

#include <doctest/doctest.h>

// A registry of names, which counts how often the registries validated it
class MTestNameRegistry final : public MRegistry
{
public: // Functions
    void Validate(const MRegistries& /*Registries*/) const override { ++ValidateCount; }

    /** Keeps Name, with the module that registers it */
    void Register(FName Name)
    {
        const FEntry* Found = Entries.Find(Name);
        CheckRegister(Name, Found != nullptr ? &Found->Name : nullptr, Found != nullptr ? Found->Module : FString());
        FEntry Entry;
        Entry.Name = Name;
        Entry.Module = FString(GetRegisteringModule());
        Entries.Add(Name, Entry);
    }

    /** The module that registered Name, or empty */
    [[nodiscard]] FString FindModule(FName Name) const
    {
        const FEntry* Found = Entries.Find(Name);
        return Found != nullptr ? Found->Module : FString();
    }

    /** How often the registries validated this one */
    mutable int32 ValidateCount = 0;

private:
    /** A registered name and its module */
    struct FEntry final
    {
        /** The name */
        FName Name;

        /** The module that registered it */
        FString Module;
    };

private: // Variables
    /** The registered names, by name */
    TMap<FName, FEntry> Entries;
};

// A module that registers one name
class MTestNameModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override { Registries.AddRegistry<MTestNameRegistry>().Register(FName("Sound")); }
};

TEST_CASE("Registering every module keeps the module with each desc, then validates and freezes the registries, after which the program owns what it adds")
{
    TArray<TUniquePtr<MModule>> Modules;
    Modules.Add(MakeUnique<MTestNameModule>());

    MRegistries Registries;
    MModule::RegisterAll(Modules, Registries);

    const MTestNameRegistry& Names = Registries.GetRegistry<MTestNameRegistry>();
    CHECK(Names.ValidateCount == 1);
    CHECK(Registries.IsFrozen());
    CHECK(Registries.GetRegisteringModule() == "Program");
    CHECK(Names.FindModule(FName("sound")) == Modules[0]->GetName());
}
