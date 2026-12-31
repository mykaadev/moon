#include "Input/Objects/MPointerOwner.h"

#include "Input/Objects/MPointers.h"

MPointerOwner::~MPointerOwner()
{
    if (Pointers != nullptr)
    {
        Pointers->Forget(*this);
    }
}
