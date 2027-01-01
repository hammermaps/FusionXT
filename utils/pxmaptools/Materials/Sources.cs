// Copyright (C) 2027 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Buffers.Binary;
using System.Text;

namespace PxMaterials;

/// <summary>Reads TGA files and the textures inside of studio models.</summary>
static class Sources
{
	public static void CutOut(Picture picture)
	{
		var p = picture.Pixels;
		for (int at = 0; at < p.Length; at += 4)
			if (p[at] < 40 && p[at + 1] < 40 && p[at + 2] > 215)
				p[at] = p[at + 1] = p[at + 2] = p[at + 3] = 0;
	}

	public static Picture ReadTga(string path)
	{
		var d = File.ReadAllBytes(path);
		int type = d[2], w = d[12] | d[13] << 8, h = d[14] | d[15] << 8, bytes = d[16] / 8;
		if (type is not (2 or 10) || bytes is not (3 or 4) || w == 0 || h == 0)
			throw new InvalidDataException("only true color TGA files are read");
		var pixels = new byte[w * h * 4];
		int at = 18 + d[0], count = 0, run = 0;
		bool repeat = false;
		bool top = (d[17] & 0x20) != 0;
		for (int i = 0; i < w * h; i++)
		{
			if (type == 10 && count == 0)
			{
				repeat = (d[at] & 0x80) != 0;
				count = (d[at++] & 0x7F) + 1;
				run = at;
				if (repeat)
					at += bytes;
			}
			int from = type == 10 && repeat ? run : at;
			int row = top ? i / w : h - 1 - i / w;
			int to = (row * w + i % w) * 4;
			pixels[to] = d[from + 2];
			pixels[to + 1] = d[from + 1];
			pixels[to + 2] = d[from];
			pixels[to + 3] = bytes == 4 ? d[from + 3] : (byte)255;
			if (type != 10 || !repeat)
				at += bytes;
			count--;
		}
		return new Picture(w, h, pixels);
	}

	/// <summary>The textures inside a studio model: indices with a palette of 256 colors.</summary>
	public static IEnumerable<(string, Picture)> ModelTextures(string path)
	{
		var d = File.ReadAllBytes(path);
		if (d.Length < 244 || Encoding.ASCII.GetString(d, 0, 4) != "IDST")
			yield break;
		int Int(int at) => BinaryPrimitives.ReadInt32LittleEndian(d.AsSpan(at));
		int number = Int(180), index = Int(184);
		for (int n = 0; n < number; n++)
		{
			int at = index + n * 80;
			string name = Encoding.Latin1.GetString(d, at, 64).Split('\0')[0];
			int flags = Int(at + 64), w = Int(at + 68), h = Int(at + 72), data = Int(at + 76);
			// chrome textures are mapped by the view, they have no relief
			if ((flags & 0x02) != 0 || name.Contains("chrome", StringComparison.OrdinalIgnoreCase) || w <= 0 || h <= 0 || data + w * h + 768 > d.Length)
				continue;
			var pixels = new byte[w * h * 4];
			for (int i = 0; i < w * h; i++)
			{
				int color = data + w * h + d[data + i] * 3;
				d.AsSpan(color, 3).CopyTo(pixels.AsSpan(i * 4));
				pixels[i * 4 + 3] = 255;
			}
			yield return (Path.GetFileNameWithoutExtension(name).ToLowerInvariant(), new Picture(w, h, pixels));
		}
	}
}
