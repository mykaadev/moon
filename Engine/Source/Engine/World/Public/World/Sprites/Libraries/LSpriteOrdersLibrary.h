#pragma once

#include "World/Sprites/Types/FSpriteOrder.h"

// Orders sprites from the back to the front, the same way in the game and in the editor
class LSpriteOrdersLibrary final
{
public: // Functions
    LSpriteOrdersLibrary() = delete;

    /** The order of Entity, which shows Sprite. Its height is 0 */
    [[nodiscard]] static FSpriteOrder Make(FEntity Entity, const struct CSpriteComponent& Sprite);

    /** Whether Left is drawn before Right, and so lies behind it */
    [[nodiscard]] static bool IsDrawnBefore(const FSpriteOrder& Left, const FSpriteOrder& Right);

    /** Whether the scene of World orders sprites of the same draw order by their height */
    [[nodiscard]] static bool IsByHeight(class MWorld& World);
};
