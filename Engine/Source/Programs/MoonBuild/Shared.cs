using System.IO.Compression;

namespace MoonBuild;

// Makes the folder and the zip that a player gets. The program is on top, so it is the first thing one sees:
//
//     CoinPilot/
//     ├─ CoinPilot.exe
//     ├─ CoinPilot.project
//     ├─ Config/                 when the project has it
//     ├─ Content/
//     ├─ Modules/                the content of the engine
//     └─ ThirdPartyNotices.txt
//
//     Shared.Make("D:/Games/CoinPilot", "CoinPilot");
static class Shared
{
    /** Puts the Shipping game Name of Project in Binaries/Share, starts that copy to see that it works, and zips it */
    public static void Make(string Project, string Name)
    {
        string Place = $"{Project}/Binaries/Share", Folder = $"{Place}/{Name}", Built = $"{Project}/Binaries/{Configuration.Shipping}";

        // The zip of an older game goes first, so nobody sends it after a share that failed
        string Zip = $"{Place}/{Name}.zip";
        Directory.CreateDirectory(Folder);
        File.Delete(Zip);
        Console.WriteLine("Copying the files of the game...");
        foreach (string Each in new[] { $"{Built}/{Name}.exe", $"{Built}/ThirdPartyNotices.txt", $"{Project}/{Name}.project" })
        {
            Files.Copy(Each, $"{Folder}/{Path.GetFileName(Each)}");
        }
        foreach (string Each in new[] { "Content", "Config" })
        {
            Files.Mirror($"{Project}/{Each}", $"{Folder}/{Each}");
        }
        Files.Mirror($"{Built}/{Generated.ShippedContent}", $"{Folder}/{Generated.ShippedContent}");

        // Only a start from the copy shows that it needs nothing else of this computer
        Console.WriteLine("Starting the copy to see that it works...");
        Test Trial = new("Share", $"{Folder}/{Name}.exe", ["-ExitAfterFrames=30"], "dummy", null, FindError);
        if (Trial.Run() is string Wrong)
        {
            throw new BuildException($"{Wrong}\nThere is no zip, as the game does not work from its own folder.");
        }

        Console.WriteLine("Making the zip...");
        ZipFile.CreateFromDirectory(Folder, Zip, CompressionLevel.Optimal, true);
        Console.WriteLine($"Ready to share: {Zip} ({new FileInfo(Zip).Length / 1048576.0:0.0} MB).");
    }

    /** The first error in the text of a started game, as the compiler writes one, or null. A missing scene is one: the game runs, but a
     *  player sees nothing */
    static string? FindError(string Text)
    {
        string? Line = Text.Split('\n').FirstOrDefault(Each => Each.Contains("Error: "));
        return Line == null ? null : $"error: {Line[(Line.IndexOf("Error: ") + "Error: ".Length)..]}";
    }
}
