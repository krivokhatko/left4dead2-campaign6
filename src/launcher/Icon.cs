// Build-time rendering of the Campaign6 badge at Windows icon sizes.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

internal static class Badge
{
    static Point[] Shape(params int[] coords)
    {
        var points = new Point[coords.Length / 2];
        for (int i = 0; i < points.Length; ++i) points[i] = new Point(coords[2*i], coords[2*i+1]);
        return points;
    }

    static byte[] Render(int size)
    {
        using (var image = new Bitmap(size, size))
        using (var g = Graphics.FromImage(image))
        using (var stream = new MemoryStream())
        using (var ink = new SolidBrush(Color.FromArgb(14, 30, 36)))
        using (var lime = new SolidBrush(Color.FromArgb(193, 244, 118)))
        using (var orange = new SolidBrush(Color.FromArgb(255, 165, 99)))
        using (var rim = new Pen(lime, 4))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.ScaleTransform(size / 128f, size / 128f);
            var tile = Shape(24,6,104,6,122,24,122,104,104,122,24,122,6,104,6,24);
            g.FillPolygon(ink, tile);
            g.DrawPolygon(rim, tile);
            g.FillPolygon(lime, Shape(47,23,99,23,94,41,60,41,54,47,52,55,84,55,94,66,88,93,77,105,36,105,24,93,37,35));
            g.FillPolygon(ink, Shape(49,70,45,87,68,87,72,70));
            g.FillRectangle(orange, 95,68,9,27);
            g.FillRectangle(orange, 86,77,27,9);
            image.Save(stream, ImageFormat.Png);
            return stream.ToArray();
        }
    }

    public static void Main(string[] args)
    {
        int[] sizes = {16, 24, 32, 48, 64, 128, 256};
        using (var icon = new BinaryWriter(File.Create(args[0])))
        {
            icon.Write((short)0);
            icon.Write((short)1);
            icon.Write((short)sizes.Length);
            int offset = 6 + sizes.Length * 16;
            var images = Array.ConvertAll(sizes, Render);
            for (int i = 0; i < sizes.Length; i++)
            {
                icon.Write((byte)(sizes[i] % 256));
                icon.Write((byte)(sizes[i] % 256));
                icon.Write((short)0);
                icon.Write((short)1);
                icon.Write((short)32);
                icon.Write(images[i].Length);
                icon.Write(offset);
                offset += images[i].Length;
            }
            foreach (var image in images) icon.Write(image);
        }
    }
}
