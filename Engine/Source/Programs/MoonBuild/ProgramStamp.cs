using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;

namespace MoonBuild;

// Writes the icon, the name and the version of a game into its finished program, or how Windows treats a tool
static class ProgramStamp
{
    // The sizes that Windows shows an icon in, in pixels
    static readonly int[] IconSizes = [16, 20, 24, 32, 40, 48, 64, 128, 256];

    // The types of resource, and the language: English, as the engine's own texts
    const int IconType = 3, IconGroupType = 14, VersionType = 16, ManifestType = 24;

    // The type of the key of packed files, and what its bytes differ by. LProgramKeyLibrary.h has the same
    const int KeyType = 777, KeyMask = 0xA7;
    const ushort Language = 0x0409;

    /** Writes Facts into Program, with the picture IconFile as its icon unless it is null */
    public static void Write(string Program, GameFacts Facts, string? IconFile)
    {
        List<byte[]> Icons = IconFile == null ? [] : Pictures.MakeIcons(IconFile, IconSizes);
        nint Update = BeginUpdateResourceW(Program, false);
        Check(Update != 0, Program);
        for (int Index = 0; Index < Icons.Count; ++Index)
        {
            Add(Update, IconType, Index + 1, Icons[Index], Program);
        }
        if (Icons.Count > 0)
        {
            Add(Update, IconGroupType, 1, MakeIconGroup(Icons), Program);
        }
        Add(Update, VersionType, 1, MakeVersion(Facts, Path.GetFileName(Program)), Program);
        Check(EndUpdateResourceW(Update, false), Program);
    }

    /** Writes Key, the 64 letters and digits that decrypt the packed files of a game, into Program */
    public static void WriteKey(string Program, string Key)
    {
        byte[] Bytes = Convert.FromHexString(Key);
        for (int Index = 0; Index < Bytes.Length; ++Index)
        {
            Bytes[Index] ^= (byte)(KeyMask + Index);
        }
        nint Update = BeginUpdateResourceW(Program, false);
        Check(Update != 0, Program);
        Add(Update, KeyType, 1, Bytes, Program);
        Check(EndUpdateResourceW(Update, false), Program);
    }

    /**
     * Makes Windows give Program all text in UTF-8 and take the names of files from it so, also paths over 260 letters where the computer
     * allows them. Whatever else is stamped on Program goes
     */
    public static void WriteManifest(string Program)
    {
        const string Manifest = "<assembly xmlns=\"urn:schemas-microsoft-com:asm.v1\" manifestVersion=\"1.0\"><application xmlns=\"urn:schemas-microsoft-com:asm.v3\"><windowsSettings>"
            + "<activeCodePage xmlns=\"http://schemas.microsoft.com/SMI/2019/WindowsSettings\">UTF-8</activeCodePage>"
            + "<longPathAware xmlns=\"http://schemas.microsoft.com/SMI/2016/WindowsSettings\">true</longPathAware></windowsSettings></application></assembly>";
        nint Update = BeginUpdateResourceW(Program, true);
        Check(Update != 0, Program);
        Add(Update, ManifestType, 1, Encoding.UTF8.GetBytes(Manifest), Program);
        Check(EndUpdateResourceW(Update, false), Program);
    }

    static void Add(nint Update, int Type, int Id, byte[] Data, string Program) => Check(UpdateResourceW(Update, Type, Id, Language, Data, Data.Length), Program);

    static void Check(bool bGood, string Program)
    {
        if (!bGood)
        {
            throw new BuildException($"The icon, the version or the manifest cannot be written to '{Program}': {new Win32Exception().Message}");
        }
    }

    /** The list of the icons of IconSizes, as Windows reads it */
    static byte[] MakeIconGroup(List<byte[]> Icons)
    {
        MemoryStream Bytes = new();
        BinaryWriter Writer = new(Bytes);
        Writer.Write((ushort)0);
        Writer.Write((ushort)1);
        Writer.Write((ushort)Icons.Count);
        for (int Index = 0; Index < Icons.Count; ++Index)
        {
            // 256 does not fit in a byte, so 0 stands for it
            byte Size = (byte)(IconSizes[Index] % 256);
            Writer.Write([Size, Size, 0, 0]);
            Writer.Write((ushort)1);
            Writer.Write((ushort)32);
            Writer.Write(Icons[Index].Length);
            Writer.Write((ushort)(Index + 1));
        }
        return Bytes.ToArray();
    }

    /** The version block that the Details tab of the file's properties shows */
    static byte[] MakeVersion(GameFacts Facts, string FileName)
    {
        uint[] Parts = [.. Facts.Version.Split('.', '-', '+', ' ').Select(Each => uint.TryParse(Each, out uint Number) ? Math.Min(Number, 65535) : 0).Concat([0u, 0u, 0u, 0u]).Take(4)];
        uint High = Parts[0] << 16 | Parts[1], Low = Parts[2] << 16 | Parts[3];
        uint[] Fixed = [0xFEEF04BD, 0x00010000, High, Low, High, Low, 0x3F, 0, 0x00040004, 1, 0, 0, 0];
        byte[][] Strings = [.. new[]
        {
            ("FileDescription", Facts.Title), ("ProductName", Facts.Title), ("FileVersion", Facts.Version), ("ProductVersion", Facts.Version), ("OriginalFilename", FileName),
        }.Select(Each => MakeBlock(Each.Item1, true, Encoding.Unicode.GetBytes(Each.Item2 + '\0')))];
        byte[] Texts = MakeBlock("StringFileInfo", true, [], MakeBlock("040904B0", true, [], Strings));
        byte[] Languages = MakeBlock("VarFileInfo", true, [], MakeBlock("Translation", false, [0x09, 0x04, 0xB0, 0x04]));
        return MakeBlock("VS_VERSION_INFO", false, [.. Fixed.SelectMany(BitConverter.GetBytes)], Texts, Languages);
    }

    /** A block of the version: its length, its name, its value and the blocks in it, each on 4 bytes */
    static byte[] MakeBlock(string Name, bool bText, byte[] Value, params byte[][] Inner)
    {
        List<byte> Bytes = [0, 0, .. BitConverter.GetBytes((ushort)(bText ? Value.Length / 2 : Value.Length)), (byte)(bText ? 1 : 0), 0, .. Encoding.Unicode.GetBytes(Name + '\0')];
        foreach (byte[] Each in (byte[][])[Value, .. Inner])
        {
            Bytes.AddRange(new byte[(4 - Bytes.Count % 4) % 4]);
            Bytes.AddRange(Each);
        }
        byte[] Length = BitConverter.GetBytes((ushort)Bytes.Count);
        (Bytes[0], Bytes[1]) = (Length[0], Length[1]);
        return [.. Bytes];
    }

    [DllImport("kernel32", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern nint BeginUpdateResourceW(string FileName, bool bDeleteExisting);

    [DllImport("kernel32", SetLastError = true)]
    static extern bool UpdateResourceW(nint Update, nint Type, nint Name, ushort Language, byte[] Data, int Length);

    [DllImport("kernel32", SetLastError = true)]
    static extern bool EndUpdateResourceW(nint Update, bool bDiscard);
}
