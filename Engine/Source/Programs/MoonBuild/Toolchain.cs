using System.Diagnostics;
using System.Text;

namespace MoonBuild;

// The programs the build runs, and the flags of each configuration
static class Toolchain
{
    /** The flags of the engine's own code and games, for the same replay on all computers; #embed is C++26, so no warning */
    public const string OwnFlags = "-ffp-contract=off -ftrivial-auto-var-init=zero -Wall -Wextra -Wshadow -Wno-c23-extensions";

    /** The language of C++ files, also for libraries */
    public const string CppFlags = "-std=c++26";

    /** Windows 10 and newer, whose functions such as GetDpiForWindow the headers then declare */
    public const string SystemFlags = "-D_WIN32_WINNT=0x0A00";

    /** The C++ and C compilers, the archiver and the linker: Clang and LLVM's own */
    public const string CppCompiler = "clang++";
    public const string CCompiler = "clang";
    public const string Archiver = "llvm-ar";

    /** -static: programs start without the compiler's files beside them; -pthread: the threads library; a .pdb beside each for debuggers, without the other format that the compiler's libraries bring */
    public static string GetLinkFlags(Configuration Configuration) => Configuration == Configuration.Shipping ? "-fuse-ld=lld -static -pthread" : "-fuse-ld=lld -static -pthread -Wl,--pdb= -Wl,--strip-debug";

    public static string GetShaderCompiler(string EngineFolder) => $"{Libraries.GetFolder(EngineFolder, "Slang")}/bin/slangc.exe";

    /** Debug shows each value while stepping; Development knows each line only; both in the PDB format */
    public static string GetFlags(Configuration Configuration) => Configuration switch
    {
        Configuration.Debug => "-g -gcodeview",
        Configuration.Development => "-O2 -gline-tables-only -gcodeview",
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

    /**
     * Makes the Ninja that Build.bat downloads read UTF-8, as the build writes it. Without asking Windows for that, a program names files
     * in the code page of the computer, and finds none in a folder such as C:/Users/José. A copy that asks goes first on PATH.
     * A Ninja that was on this computer already stays as it is: the one from its authors asks by itself
     */
    public static void PrepareNinja(string EngineFolder)
    {
        string Search = Environment.GetEnvironmentVariable("PATH")!;
        string Downloaded = Files.Full(Search.Split(';')[0], "ninja.exe"), Folder = $"{EngineFolder}/Intermediate/Ninja", Copy = $"{Folder}/ninja.exe";
        if (!Downloaded.StartsWith($"{EngineFolder}/Intermediate/Toolchain/", StringComparison.OrdinalIgnoreCase))
        {
            return;
        }

        // The copy has the time of its original, so another toolchain makes it again; it gets its name when it is whole
        DateTime Time = File.GetLastWriteTimeUtc(Downloaded);
        if (File.GetLastWriteTimeUtc(Copy) != Time)
        {
            string Partial = Copy + ".partial";
            Directory.CreateDirectory(Folder);
            File.Copy(Downloaded, Partial, true);
            ProgramStamp.WriteManifest(Partial);
            File.SetLastWriteTimeUtc(Partial, Time);
            File.Move(Partial, Copy, true);
        }
        Environment.SetEnvironmentVariable("PATH", $"{Folder};{Search}");

        // The shader compiler then looks its own output over. A shader that breaks the rules of SPIR-V can crash the driver
        Environment.SetEnvironmentVariable("SLANG_RUN_SPIRV_VALIDATION", "1");
    }

    /** Runs Program with Arguments in Folder and gives its exit code. Written gets each line of its output, which goes to ours without it */
    public static int Run(string Program, IEnumerable<string> Arguments, string Folder, Action<string>? Written = null)
    {
        ProcessStartInfo Info = new(Program, Arguments);
        Info.WorkingDirectory = Folder;
        Info.RedirectStandardOutput = Written != null;
        Info.StandardOutputEncoding = Written != null ? Encoding.UTF8 : null;
        try
        {
            using Process Started = Process.Start(Info)!;
            while (Written != null && Started.StandardOutput.ReadLine() is string Line)
            {
                Written(Line);
            }
            Started.WaitForExit();
            return Started.ExitCode;
        }
        catch (System.ComponentModel.Win32Exception)
        {
            throw new BuildException($"Cannot start '{Program}'. Build with Engine/Build.bat, which finds or downloads the tools.");
        }
    }
}
