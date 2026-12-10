#include "Modules/MModule.h"

// The asset files, their registry and their loading; the module has nothing to register
class MAssetsModule final : public MModule
{
};

IMPLEMENT_MODULE(MAssetsModule)
