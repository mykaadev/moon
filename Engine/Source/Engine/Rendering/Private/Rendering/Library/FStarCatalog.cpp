#include "Rendering/Library/FStarCatalog.h"

#include "Math/FLinearColor.h"
#include "Math/MRandomStream.h"

// A star as star charts give it: its hours and degrees in the sky of the year 2000, its magnitude, less for a brighter
// one, and its color, from -0.3 for blue to 2 for red
struct FChartStar final
{
    /** Where it is: hours around from the point of spring, and degrees north */
    float Hours;
    float Degrees;

    /** How bright and how red it is */
    float Magnitude;
    float Redness;
};

// clang-format off
static constexpr FChartStar BrightStars[] = {
    // Ursa Major
    {11.062f, 61.75f, 1.79f, 1.07f}, {11.031f, 56.38f, 2.37f, -0.02f}, {11.897f, 53.69f, 2.44f, 0.00f},
    {12.257f, 57.03f, 3.31f, 0.08f}, {12.900f, 55.96f, 1.77f, -0.02f}, {13.399f, 54.93f, 2.23f, 0.02f},
    {13.792f, 49.31f, 1.86f, -0.19f}, {10.372f, 41.50f, 3.05f, 1.59f}, {8.987f, 48.04f, 3.14f, 0.19f},
    {11.161f, 44.50f, 3.01f, 1.14f}, {8.504f, 60.72f, 3.36f, 0.85f}, {9.548f, 51.68f, 3.17f, 0.46f},
    {11.308f, 33.09f, 3.48f, 1.40f}, {10.285f, 42.91f, 3.45f, 0.03f},
    // Ursa Minor
    {2.530f, 89.26f, 1.98f, 0.60f}, {14.845f, 74.16f, 2.08f, 1.47f}, {15.346f, 71.83f, 3.05f, 0.05f},
    {16.292f, 75.76f, 4.95f, 0.37f}, {15.734f, 77.79f, 4.32f, 0.04f}, {16.766f, 82.04f, 4.23f, 0.89f},
    {17.537f, 86.59f, 4.36f, 0.02f},
    // Cassiopeia
    {0.675f, 56.54f, 2.23f, 1.17f}, {0.153f, 59.15f, 2.27f, 0.34f}, {0.945f, 60.72f, 2.47f, -0.15f},
    {1.430f, 60.24f, 2.68f, 0.13f}, {1.907f, 63.67f, 3.38f, -0.15f},
    // Cepheus
    {21.310f, 62.59f, 2.44f, 0.22f}, {23.656f, 77.63f, 3.21f, 1.03f}, {21.478f, 70.56f, 3.23f, -0.22f},
    {22.181f, 58.20f, 3.35f, 1.57f}, {22.828f, 66.20f, 3.52f, 1.05f},
    // Andromeda
    {0.140f, 29.09f, 2.06f, -0.11f}, {1.162f, 35.62f, 2.05f, 1.58f}, {2.065f, 42.33f, 2.26f, 1.37f},
    {0.655f, 30.86f, 3.27f, 1.28f},
    // Pegasus
    {23.079f, 15.21f, 2.49f, -0.04f}, {23.063f, 28.08f, 2.42f, 1.67f}, {0.221f, 15.18f, 2.83f, -0.23f},
    {21.736f, 9.88f, 2.39f, 1.53f}, {22.717f, 30.22f, 2.94f, 0.86f}, {22.691f, 10.83f, 3.40f, -0.09f},
    {22.170f, 6.20f, 3.53f, 0.08f},
    // Perseus
    {3.405f, 49.86f, 1.79f, 0.48f}, {3.136f, 40.96f, 2.12f, -0.05f}, {3.902f, 31.88f, 2.85f, 0.12f},
    {3.964f, 40.01f, 2.89f, -0.18f}, {3.080f, 53.51f, 2.93f, 0.70f}, {3.715f, 47.79f, 3.01f, -0.13f},
    {3.086f, 38.84f, 3.39f, 1.65f}, {2.845f, 55.90f, 3.76f, 1.68f},
    // Aries and Triangulum
    {2.120f, 23.46f, 2.00f, 1.15f}, {1.911f, 20.81f, 2.64f, 0.13f}, {2.159f, 34.99f, 3.00f, 0.14f},
    {1.885f, 29.58f, 3.41f, 0.49f},
    // Auriga
    {5.278f, 46.00f, 0.08f, 0.80f}, {5.992f, 44.95f, 1.90f, 0.08f}, {5.995f, 37.21f, 2.62f, -0.08f},
    {4.950f, 33.17f, 2.69f, 1.53f}, {5.109f, 41.23f, 3.17f, -0.18f}, {5.033f, 43.82f, 2.99f, 0.54f},
    // Taurus, with the Pleiades and the Hyades
    {4.599f, 16.51f, 0.85f, 1.54f}, {5.438f, 28.61f, 1.65f, -0.13f}, {3.791f, 24.11f, 2.87f, -0.09f},
    {3.819f, 24.05f, 3.63f, -0.08f}, {3.748f, 24.11f, 3.70f, -0.11f}, {3.763f, 24.37f, 3.87f, -0.07f},
    {3.772f, 23.95f, 4.18f, -0.06f}, {3.754f, 24.47f, 4.30f, -0.11f}, {5.627f, 21.14f, 3.00f, -0.19f},
    {4.478f, 15.87f, 3.40f, 0.18f}, {4.330f, 15.63f, 3.65f, 0.99f}, {4.382f, 17.54f, 3.76f, 0.98f},
    {4.477f, 19.18f, 3.53f, 1.01f}, {4.011f, 12.49f, 3.47f, -0.12f},
    // Orion
    {5.919f, 7.41f, 0.50f, 1.85f}, {5.242f, -8.20f, 0.13f, -0.03f}, {5.419f, 6.35f, 1.64f, -0.22f},
    {5.604f, -1.20f, 1.70f, -0.18f}, {5.679f, -1.94f, 1.77f, -0.21f}, {5.533f, -0.30f, 2.23f, -0.22f},
    {5.796f, -9.67f, 2.06f, -0.17f}, {5.591f, -5.91f, 2.77f, -0.24f}, {5.588f, -5.39f, 4.00f, 0.00f},
    {5.646f, -2.60f, 3.80f, -0.24f}, {5.585f, 9.93f, 3.33f, -0.18f}, {4.831f, 6.96f, 3.19f, 0.45f},
    {5.408f, -2.40f, 3.36f, -0.17f},
    // Gemini
    {7.755f, 28.03f, 1.14f, 1.00f}, {7.577f, 31.89f, 1.58f, 0.03f}, {6.629f, 16.40f, 1.93f, 0.00f},
    {6.732f, 25.13f, 2.98f, 1.40f}, {6.383f, 22.51f, 2.88f, 1.64f}, {6.248f, 22.51f, 3.28f, 1.60f},
    {7.335f, 21.98f, 3.53f, 0.34f}, {6.755f, 12.90f, 3.36f, 0.43f},
    // Canis Minor and Canis Major
    {7.655f, 5.22f, 0.34f, 0.42f}, {7.453f, 8.29f, 2.90f, -0.09f}, {6.752f, -16.72f, -1.46f, 0.00f},
    {6.977f, -28.97f, 1.50f, -0.21f}, {7.140f, -26.39f, 1.84f, 0.68f}, {6.378f, -17.96f, 1.98f, -0.23f},
    {7.402f, -29.30f, 2.45f, -0.08f}, {6.338f, -30.06f, 3.02f, -0.19f}, {7.050f, -23.83f, 3.02f, -0.08f},
    // Lepus and Columba
    {5.545f, -17.82f, 2.58f, 0.21f}, {5.471f, -20.76f, 2.84f, 0.82f}, {5.661f, -34.07f, 2.64f, -0.12f},
    {5.850f, -35.77f, 3.12f, 1.16f},
    // Leo
    {10.140f, 11.97f, 1.35f, -0.11f}, {11.818f, 14.57f, 2.14f, 0.09f}, {10.333f, 19.84f, 2.01f, 1.15f},
    {11.235f, 20.52f, 2.56f, 0.12f}, {9.764f, 23.77f, 2.98f, 0.80f}, {11.237f, 15.43f, 3.34f, 0.00f},
    {10.278f, 23.42f, 3.44f, 0.31f}, {10.122f, 16.76f, 3.52f, -0.03f}, {9.879f, 26.01f, 3.88f, 1.22f},
    // Virgo
    {13.420f, -11.16f, 1.04f, -0.23f}, {12.694f, -1.45f, 2.74f, 0.36f}, {13.036f, 10.96f, 2.83f, 0.94f},
    {12.927f, 3.40f, 3.38f, 1.58f}, {13.578f, -0.60f, 3.37f, 0.11f},
    // Bootes
    {14.261f, 19.18f, -0.05f, 1.23f}, {14.750f, 27.07f, 2.37f, 0.97f}, {13.911f, 18.40f, 2.68f, 0.58f},
    {14.535f, 38.31f, 3.03f, 0.19f}, {15.032f, 40.39f, 3.50f, 0.97f}, {15.258f, 33.31f, 3.47f, 0.95f},
    {14.531f, 30.37f, 3.58f, 1.30f},
    // Corona Borealis and Canes Venatici
    {15.578f, 26.71f, 2.23f, -0.02f}, {15.464f, 29.11f, 3.68f, 0.28f}, {15.712f, 26.30f, 3.84f, 0.00f},
    {15.549f, 31.36f, 4.14f, -0.13f}, {15.960f, 26.88f, 4.15f, 1.23f}, {12.934f, 38.32f, 2.81f, -0.12f},
    // Hercules
    {16.504f, 21.49f, 2.77f, 0.94f}, {16.688f, 31.60f, 2.81f, 0.65f}, {16.715f, 38.92f, 3.53f, 0.92f},
    {17.005f, 30.93f, 3.92f, -0.01f}, {17.251f, 36.81f, 3.16f, 1.44f}, {17.251f, 24.84f, 3.14f, 0.08f},
    {17.244f, 14.39f, 3.08f, 1.44f}, {17.774f, 27.72f, 3.42f, 0.75f},
    // Lyra
    {18.616f, 38.78f, 0.03f, 0.00f}, {18.835f, 33.36f, 3.45f, 0.00f}, {18.982f, 32.69f, 3.24f, -0.05f},
    // Cygnus
    {20.690f, 45.28f, 1.25f, 0.09f}, {20.371f, 40.26f, 2.20f, 0.68f}, {20.770f, 33.97f, 2.46f, 1.03f},
    {19.750f, 45.13f, 2.87f, -0.03f}, {19.512f, 27.96f, 3.08f, 1.13f}, {21.216f, 30.23f, 3.20f, 0.99f},
    // Aquila and Sagitta
    {19.846f, 8.87f, 0.77f, 0.22f}, {19.771f, 10.61f, 2.72f, 1.52f}, {19.922f, 6.41f, 3.71f, 0.86f},
    {19.090f, 13.86f, 2.99f, 0.01f}, {20.188f, -0.82f, 3.23f, -0.07f}, {19.425f, 3.11f, 3.36f, 0.32f},
    {19.104f, -4.88f, 3.44f, -0.09f}, {19.979f, 19.49f, 3.47f, 1.57f},
    // Delphinus
    {20.626f, 14.60f, 3.63f, 0.44f}, {20.661f, 15.91f, 3.77f, -0.06f}, {20.777f, 16.12f, 4.27f, 1.00f},
    {20.724f, 15.07f, 4.43f, 0.32f}, {20.553f, 11.30f, 4.03f, -0.13f},
    // Draco
    {17.943f, 51.49f, 2.23f, 1.52f}, {17.507f, 52.30f, 2.79f, 0.98f}, {16.400f, 61.51f, 2.74f, 0.91f},
    {17.146f, 65.71f, 3.17f, -0.12f}, {19.209f, 67.66f, 3.07f, 1.00f}, {15.416f, 58.97f, 3.29f, 1.16f},
    {14.073f, 64.38f, 3.65f, -0.05f},
    // Ophiuchus and Serpens
    {17.582f, 12.56f, 2.07f, 0.15f}, {17.173f, -15.72f, 2.43f, 0.06f}, {16.619f, -10.57f, 2.56f, 0.02f},
    {16.239f, -3.69f, 2.75f, 1.58f}, {17.725f, 4.57f, 2.77f, 1.17f}, {16.961f, 9.38f, 3.20f, 1.15f},
    {16.305f, -4.69f, 3.23f, 0.97f}, {15.738f, 6.43f, 2.65f, 1.17f}, {18.355f, -2.90f, 3.26f, 0.94f},
    // Libra
    {15.283f, -9.38f, 2.61f, -0.11f}, {14.848f, -16.04f, 2.75f, 0.15f},
    // Scorpius
    {16.490f, -26.43f, 1.06f, 1.83f}, {17.560f, -37.10f, 1.62f, -0.22f}, {17.622f, -43.00f, 1.87f, 0.40f},
    {16.006f, -22.62f, 2.32f, -0.12f}, {16.836f, -34.29f, 2.29f, 1.15f}, {17.708f, -39.03f, 2.41f, -0.22f},
    {16.091f, -19.81f, 2.62f, -0.07f}, {17.513f, -37.30f, 2.70f, -0.22f}, {16.598f, -28.22f, 2.82f, -0.25f},
    {15.981f, -26.11f, 2.89f, -0.19f}, {16.353f, -25.59f, 2.88f, 0.13f}, {17.793f, -40.13f, 3.03f, 0.51f},
    {16.864f, -38.05f, 3.04f, -0.21f}, {17.203f, -43.24f, 3.33f, 0.41f}, {16.910f, -42.36f, 3.62f, 1.37f},
    // Sagittarius
    {18.403f, -34.38f, 1.85f, -0.03f}, {18.921f, -26.30f, 2.05f, -0.22f}, {19.044f, -29.88f, 2.59f, 0.08f},
    {18.350f, -29.83f, 2.70f, 1.38f}, {18.466f, -25.42f, 2.81f, 1.04f}, {19.163f, -21.02f, 2.89f, 0.35f},
    {18.097f, -30.42f, 2.99f, 1.00f}, {18.761f, -26.99f, 3.17f, -0.11f}, {19.116f, -27.67f, 3.32f, 1.19f},
    {18.294f, -36.76f, 3.11f, 1.56f},
    // Capricornus and Aquarius
    {21.784f, -16.13f, 2.81f, 0.29f}, {20.350f, -14.78f, 3.08f, 0.79f}, {20.301f, -12.54f, 3.57f, 0.94f},
    {21.526f, -5.57f, 2.90f, 0.83f}, {22.096f, -0.32f, 2.94f, 0.98f}, {22.911f, -15.82f, 3.27f, 0.05f},
    // Cetus and Piscis Austrinus
    {22.961f, -29.62f, 1.16f, 0.09f}, {0.726f, -17.99f, 2.04f, 1.02f}, {3.038f, 4.09f, 2.53f, 1.64f},
    {1.143f, -10.18f, 3.45f, 1.16f}, {2.722f, 3.24f, 3.47f, 0.09f}, {1.734f, -15.94f, 3.50f, 0.72f},
    // Eridanus, Phoenix and Hydrus
    {1.629f, -57.24f, 0.46f, -0.16f}, {5.131f, -5.09f, 2.79f, 0.13f}, {2.971f, -40.30f, 2.90f, 0.14f},
    {3.967f, -13.51f, 2.95f, 1.59f}, {0.438f, -42.31f, 2.39f, 1.09f}, {1.101f, -46.72f, 3.31f, 0.89f},
    {0.429f, -77.25f, 2.80f, 0.62f}, {1.980f, -61.57f, 2.86f, 0.28f},
    // Grus, Pavo and Tucana
    {22.137f, -46.96f, 1.74f, -0.13f}, {22.711f, -46.88f, 2.10f, 1.60f}, {21.899f, -37.36f, 3.01f, -0.12f},
    {20.427f, -56.74f, 1.94f, -0.20f}, {22.308f, -60.26f, 2.86f, 1.39f},
    // Centaurus
    {14.660f, -60.83f, -0.27f, 0.71f}, {14.064f, -60.37f, 0.61f, -0.23f}, {14.111f, -36.37f, 2.06f, 1.01f},
    {12.692f, -48.96f, 2.17f, -0.01f}, {13.665f, -53.47f, 2.30f, -0.22f}, {14.592f, -42.16f, 2.31f, -0.19f},
    {13.926f, -47.29f, 2.55f, -0.22f}, {12.139f, -50.72f, 2.60f, -0.12f}, {13.343f, -36.71f, 2.75f, 0.04f},
    // Crux and Musca
    {12.443f, -63.10f, 0.77f, -0.24f}, {12.795f, -59.69f, 1.25f, -0.23f}, {12.519f, -57.11f, 1.63f, 1.59f},
    {12.252f, -58.75f, 2.80f, -0.23f}, {12.356f, -60.40f, 3.59f, 1.42f}, {12.620f, -69.14f, 2.69f, -0.20f},
    // Carina
    {6.399f, -52.70f, -0.72f, 0.15f}, {9.220f, -69.72f, 1.68f, 0.00f}, {8.375f, -59.51f, 1.86f, 1.28f},
    {9.285f, -59.28f, 2.25f, 0.18f}, {10.716f, -64.39f, 2.76f, -0.22f}, {9.785f, -65.07f, 2.96f, 0.27f},
    // Vela and Puppis
    {8.158f, -47.34f, 1.78f, -0.22f}, {8.745f, -54.71f, 1.96f, 0.04f}, {9.133f, -43.43f, 2.21f, 1.66f},
    {9.369f, -55.01f, 2.50f, -0.18f}, {10.779f, -49.42f, 2.69f, 0.90f}, {8.060f, -40.00f, 2.25f, -0.26f},
    {7.286f, -37.10f, 2.70f, 1.62f}, {8.126f, -24.30f, 2.81f, 0.43f}, {6.832f, -50.61f, 2.93f, 1.20f},
    // Hydra, Corvus, Cancer and Lynx
    {9.460f, -8.66f, 1.98f, 1.44f}, {13.315f, -23.17f, 3.00f, 0.92f}, {8.923f, 5.95f, 3.11f, 1.00f},
    {10.827f, -16.19f, 3.11f, 1.25f}, {14.106f, -26.68f, 3.27f, 1.12f}, {12.263f, -17.54f, 2.59f, -0.11f},
    {12.573f, -23.40f, 2.65f, 0.89f}, {12.498f, -16.52f, 2.95f, -0.05f}, {12.169f, -22.62f, 3.00f, 1.33f},
    {9.351f, 34.39f, 3.13f, 1.55f}, {8.275f, 9.19f, 3.52f, 1.48f},
    // Triangulum Australe, Ara and Lupus
    {16.811f, -69.03f, 1.92f, 1.44f}, {15.919f, -63.43f, 2.85f, 0.29f}, {15.315f, -68.68f, 2.89f, 0.00f},
    {17.422f, -55.53f, 2.85f, 1.46f}, {17.531f, -49.88f, 2.95f, -0.17f}, {14.699f, -47.39f, 2.30f, -0.20f},
    {14.976f, -43.13f, 2.68f, -0.22f}, {15.586f, -41.17f, 2.78f, -0.20f},
};
// clang-format on

// The dimmest of the bright stars' magnitude where the made-up ones start, the dimmest an eye sees, and how many are made up
static constexpr float FirstDim = 3.3f;
static constexpr float LastDim = 6.4f;
static constexpr int32 DimStars = 5200;

/** The direction Hours around and Degrees north, with the pole star up. The engine's right is the other way around than a
 *  star chart's, so the hours go to the left, as they do for a person who looks up */
static FVector GetDirection(float Hours, float Degrees)
{
    const float Around = FMath::DegreesToRadians(Hours * 15.0f);
    const float North = FMath::DegreesToRadians(Degrees);
    return FVector(FMath::Cos(North) * FMath::Cos(Around), -FMath::Cos(North) * FMath::Sin(Around), FMath::Sin(North));
}

/** The color of a star of Redness, as bright as white: that of a glowing body as hot as the star */
static FLinearColor GetColor(float Redness)
{
    const float Heat = 4600.0f * (1.0f / (0.92f * Redness + 1.7f) + 1.0f / (0.92f * Redness + 0.62f));
    const float Warmth = FMath::Clamp((6600.0f - Heat) / 3600.0f, 0.0f, 1.0f);
    const float Cold = FMath::Clamp((Heat - 6600.0f) / 9000.0f, 0.0f, 1.0f);
    const FLinearColor Color = FLinearColor(1.0f - 0.38f * Cold, 1.0f - 0.36f * Warmth - 0.20f * Cold, 1.0f - 0.72f * Warmth);
    const float Brightness = 0.2126f * Color.R + 0.7152f * Color.G + 0.0722f * Color.B;
    return Color * (1.0f / Brightness);
}

FStarCatalog::FAxes FStarCatalog::GetGalaxy()
{
    // The middle of the galaxy lies in Sagittarius, its north pole in the Hair of Berenice
    const FVector Middle = GetDirection(17.7611f, -28.936f);
    const FVector North = GetDirection(12.8573f, 27.128f);
    const FVector Side = FVector::CrossProduct(Middle, North).GetSafeNormal();
    return FAxes(FVector::CrossProduct(North, Side).GetSafeNormal(), Side, North);
}

TArray<FStarCatalog::FStar> FStarCatalog::MakeStars()
{
    const FAxes Galaxy = GetGalaxy();
    TArray<FStar> Stars;
    const auto Add = [&Stars](const FVector& Direction, float Magnitude, float Redness)
    {
        const FLinearColor Color = GetColor(Redness);
        FStar Star;
        Star.Direction = Direction;
        Star.Magnitude = Magnitude;
        Star.Color = FVector(Color.R, Color.G, Color.B);
        Stars.Add(Star);
    };
    for (const FChartStar& Star : BrightStars)
    {
        const FVector Direction = GetDirection(Star.Hours, Star.Degrees);
        Add(FVector(FVector::DotProduct(Direction, Galaxy.X), FVector::DotProduct(Direction, Galaxy.Y),
            FVector::DotProduct(Direction, Galaxy.Z)),
            Star.Magnitude, Star.Redness);
    }

    // The dim ones: three times as many for each magnitude, and denser along the Milky Way
    MRandomStream Random(1610);
    while (Stars.Num() < static_cast<int32>(std::size(BrightStars)) + DimStars)
    {
        const float North = Random.FloatInRange(-1.0f, 1.0f);
        const float Around = Random.FloatInRange(-FMath::Pi, FMath::Pi);
        if (!Random.Chance(0.3f + 0.7f * FMath::Exp(-FMath::Abs(North) / 0.2f)))
        {
            continue;
        }
        const float Out = FMath::Sqrt(1.0f - North * North);
        const float Steps = FMath::Pow(3.0f, LastDim - FirstDim);
        const float Magnitude = FirstDim + FMath::Log(1.0f + Random.Fraction() * (Steps - 1.0f)) / FMath::Log(3.0f);
        Add(FVector(Out * FMath::Cos(Around), Out * FMath::Sin(Around), North), Magnitude, Random.FloatInRange(-0.2f, 1.6f));
    }
    return Stars;
}
