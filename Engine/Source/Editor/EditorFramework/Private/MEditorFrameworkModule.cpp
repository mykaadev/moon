#include "Modules/MModule.h"

// What every editor module builds on: the editor registries, the editor context and the shared
// editor widgets; the module has nothing to register yet
class MEditorFrameworkModule final : public MModule
{
};

IMPLEMENT_MODULE(MEditorFrameworkModule)
