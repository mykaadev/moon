#pragma once

#include "Core/CoreMinimal.h"
#include "Platform/Types/FSplashPictureData.h"

// Draws all of a splash but its text, on the processor, before the GPU is ready
class LSplashPictureLibrary final
{
public: // Functions
    LSplashPictureLibrary() = delete;

    /** The picture at Scale pixels for each point, with the part that never moves */
    [[nodiscard]] static FSplashPictureData Make(float Scale);

    /** Draws the splash into Pixels after Seconds, with Progress from 0 to 1; MoonX in points */
    static void Draw(const FSplashPictureData& Data, TArrayView<uint32> Pixels, float Seconds, float Progress, float MoonX);

    /** Value from 0 to 1, fast at first and slow at the end, after Time of something that takes 1 */
    [[nodiscard]] static float Ease(float Time);

    /** The color from A to B, each 0xRRGGBB, where Amount goes from 0 to 1 */
    [[nodiscard]] static uint32 Mix(uint32 A, uint32 B, float Amount);

private: // Functions
    /** The height of the hills at X, both in points: the curve of the design */
    [[nodiscard]] static float GetRidge(float X);

    /** Draws the moon: a disc with the round shadow that gives it its shape, and its glow */
    static void DrawMoon(const FSplashPictureData& Data, TArrayView<uint32> Pixels, float Seconds, float MoonX);

    /** Draws the stars, each a little brighter and darker over time */
    static void DrawStars(const FSplashPictureData& Data, TArrayView<uint32> Pixels, float Seconds);
};
