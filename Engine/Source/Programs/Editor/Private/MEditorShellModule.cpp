#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The editor shell's one module class: the hook through which the shell's own tools register their descs
class MEditorShellModule final : public MModule
{
public: // Functions
    void Register(MRegistries& /*Registries*/) override {}
};

IMPLEMENT_MODULE(MEditorShellModule)
