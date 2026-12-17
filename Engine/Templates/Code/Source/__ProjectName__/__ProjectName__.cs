class {{ProjectName}} : Game
{
    // The parts of the engine that the game uses. Take one away and the game is smaller, without its components
    string[] Dependencies =
    [
        "Application", "Atmosphere", "Audio", "Blockout", "GameUI", "Gameplay", "Input", "Physics2D", "Physics3D", "Terrain",
    ];
}
