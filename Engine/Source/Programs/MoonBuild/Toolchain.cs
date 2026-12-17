using System.Diagnostics;

namespace MoonBuild;

// The programs the build runs, and the flags of each configuration
static class Toolchain
{
    /** The flags of the engine's own code and of games.
     *  -ffp-contract=off: a product and a sum are never joined, which rounds another way, so a replay is the same on all computers.
     *  -ftrivial-auto-var-init=zero: a local C struct, such as VkSubmitInfo2 Info, starts as zero */
    public const string OwnFlags = "-freflection -ffp-contract=off -ftrivial-auto-var-init=zero -Wall -Wextra -Wshadow";

    /** The language of C++ files, also for libraries */
    public const string CppFlags = "-std=c++26";

    /** -static: programs start without the files of the compiler beside them, also on a player's computer */
    public const string LinkFlags = "-static";

    public static string GetShaderCompiler(string EngineFolder) => $"{Libraries.GetFolder(EngineFolder, "Slang")}/bin/slangc.exe";

    /** Debug shows each value while one steps through the code. Development knows the line of each function only, which makes
     *  programs a third of the size and builds a quarter faster */
    public static string GetFlags(Configuration Configuration) => Configuration switch
    {
        Configuration.Debug => "-g",
        Configuration.Development => "-O2 -g1",
        _ => "-O2 -DNDEBUG",
    };

    /** The defines that tell the engine's code how it is built */
    public static string[] GetDefines(Configuration Configuration, string Version) =>
    [
        $"ENGINE_BUILD_DEBUG={(Configuration == Configuration.Debug ? 1 : 0)}",
        $"ENGINE_BUILD_DEVELOPMENT={(Configuration == Configuration.Development ? 1 : 0)}",
        $"ENGINE_BUILD_SHIPPING={(Configuration == Configuration.Shipping ? 1 : 0)}",
        $"ENGINE_VERSION_TEXT=\"{Version}\"",
    ];

    /** Runs Program with Arguments in Folder, its output going to ours. Gives its exit code */
    public static int Run(string Program, IEnumerable<string> Arguments, string Folder)
    {
        ProcessStartInfo Info = new(Program, Arguments);
        Info.WorkingDirectory = Folder;
        try
        {
            using Process Started = Process.Start(Info)!;
            Started.WaitForExit();
            return Started.ExitCode;
        }
        catch (System.ComponentModel.Win32Exception)
        {
            throw new BuildException($"Cannot start '{Program}'. Build with Engine/Build.bat, which finds or downloads the tools.");
        }
    }
}
