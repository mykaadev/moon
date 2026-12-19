using System.Runtime.InteropServices;

namespace MoonBuild;

// Pictures in other sizes, made by the picture library that every Windows has
static class Pictures
{
    const int ColorsWithAlpha = 0x26200A, Smooth = 7;

    /** The picture File as a PNG in each of Sizes, in the middle of a square */
    public static List<byte[]> MakeIcons(string File, int[] Sizes)
    {
        StartupInput Input = new(1, 0, 0, 0);
        Check(GdiplusStartup(out nint Token, in Input, 0), File);
        string Place = Path.Combine(Path.GetTempPath(), $"Icon-{Guid.NewGuid()}.png");
        string Picked = Path.Combine(Path.GetTempPath(), $"Icon-{Guid.NewGuid()}-Picked");
        try
        {
            System.IO.File.WriteAllBytes(Picked, ReadData(File));
            Check(GdipLoadImageFromFile(Picked, out nint Picture), File);
            List<byte[]> Made = [.. Sizes.Select(Size => MakeIcon(Picture, Size, Place, File))];
            GdipDisposeImage(Picture);
            return Made;
        }
        finally
        {
            System.IO.File.Delete(Place);
            System.IO.File.Delete(Picked);
            GdiplusShutdown(Token);
        }
    }

    /** The bytes after the line #~ data of the asset file File: the picture it holds */
    static byte[] ReadData(string File)
    {
        byte[] Whole = System.IO.File.ReadAllBytes(File);
        byte[] Mark = System.Text.Encoding.ASCII.GetBytes("#~ data\n");
        int Found = Whole.AsSpan().IndexOf(Mark);
        return Found < 0 ? Whole : Whole[(Found + Mark.Length)..];
    }

    static byte[] MakeIcon(nint Picture, int Size, string Place, string File)
    {
        GdipGetImageWidth(Picture, out uint Width);
        GdipGetImageHeight(Picture, out uint Height);
        double Scale = (double)Size / Math.Max(Width, Height);
        int Wide = Math.Max(1, (int)Math.Round(Width * Scale)), High = Math.Max(1, (int)Math.Round(Height * Scale));
        Check(GdipCreateBitmapFromScan0(Size, Size, 0, ColorsWithAlpha, 0, out nint Icon), File);
        Check(GdipGetImageGraphicsContext(Icon, out nint Graphics), File);
        GdipSetInterpolationMode(Graphics, Smooth);
        Check(GdipDrawImageRectI(Graphics, Picture, (Size - Wide) / 2, (Size - High) / 2, Wide, High), File);
        GdipDeleteGraphics(Graphics);
        Guid Png = new("557cf406-1a04-11d3-9a73-0000f81ef32e");
        Check(GdipSaveImageToFile(Icon, Place, in Png, 0), File);
        GdipDisposeImage(Icon);
        return System.IO.File.ReadAllBytes(Place);
    }

    static void Check(int Status, string File)
    {
        if (Status != 0)
        {
            throw new BuildException($"The icon '{File}' cannot be read. Choose a PNG or a JPG picture.");
        }
    }

    record struct StartupInput(uint Version, nint Callback, int NoThread, int NoCodecs);

    [DllImport("gdiplus")]
    static extern int GdiplusStartup(out nint Token, in StartupInput Input, nint Output);

    [DllImport("gdiplus")]
    static extern void GdiplusShutdown(nint Token);

    [DllImport("gdiplus", CharSet = CharSet.Unicode)]
    static extern int GdipLoadImageFromFile(string FileName, out nint Image);

    [DllImport("gdiplus")]
    static extern int GdipDisposeImage(nint Image);

    [DllImport("gdiplus")]
    static extern int GdipGetImageWidth(nint Image, out uint Width);

    [DllImport("gdiplus")]
    static extern int GdipGetImageHeight(nint Image, out uint Height);

    [DllImport("gdiplus")]
    static extern int GdipCreateBitmapFromScan0(int Width, int Height, int Stride, int Format, nint Pixels, out nint Bitmap);

    [DllImport("gdiplus")]
    static extern int GdipGetImageGraphicsContext(nint Image, out nint Graphics);

    [DllImport("gdiplus")]
    static extern int GdipSetInterpolationMode(nint Graphics, int Mode);

    [DllImport("gdiplus")]
    static extern int GdipDrawImageRectI(nint Graphics, nint Image, int X, int Y, int Width, int Height);

    [DllImport("gdiplus")]
    static extern int GdipDeleteGraphics(nint Graphics);

    [DllImport("gdiplus", CharSet = CharSet.Unicode)]
    static extern int GdipSaveImageToFile(nint Image, string FileName, in Guid Encoder, nint Parameters);
}
