// Copyright (C) 2027 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

namespace PxMaterials;

/// <summary>An image with 8 bits per channel, RGBA, top row first.</summary>
public sealed record Picture(int Width, int Height, byte[] Pixels);

/// <summary>DDS files with all mip levels: BC7 for colors, BC5 for normals.</summary>
public static class Dds
{
	// BC5 "typeless" is what the engine loads as the format whose normals the renderer decodes
	const int FormatBc5 = 82;
	const int FormatBc7 = 98;

	static readonly int[] Weights = { 0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64 };

	public static void WriteColor(string path, Picture picture) => Write(path, picture, FormatBc7, EncodeBc7, Half);

	/// <summary>Writes a map of unit normals (xyz in rgb). The renderer reads x from green and y from red.</summary>
	public static void WriteNormal(string path, Picture picture) => Write(path, picture, FormatBc5, EncodeBc5, HalfNormals);

	delegate void Encoder(ReadOnlySpan<byte> block, Span<byte> output);

	static void Write(string path, Picture picture, int format, Encoder encode, Func<Picture, Picture> half)
	{
		int mips = 1;
		for (int size = Math.Max(picture.Width, picture.Height); size > 1; size >>= 1)
			mips++;

		Directory.CreateDirectory(Path.GetDirectoryName(path)!);
		using var writer = new BinaryWriter(File.Create(path));
		var header = new int[37];
		header[0] = 0x20534444;	// "DDS "
		header[1] = 124;
		header[2] = 0x000A1007;	// caps, height, width, pixel format, mip count, linear size
		header[3] = picture.Height;
		header[4] = picture.Width;
		header[5] = (picture.Width + 3) / 4 * ((picture.Height + 3) / 4) * 16;
		header[7] = mips;
		header[19] = 32;
		header[20] = 4;		// four character code
		header[21] = 0x30315844;	// "DX10"
		header[27] = 0x401008;	// complex, texture, mipmaps
		header[32] = format;
		header[33] = 3;		// two dimensions
		header[35] = 1;		// one image
		foreach (int value in header)
			writer.Write(value);

		Span<byte> block = stackalloc byte[64];
		Span<byte> output = stackalloc byte[16];
		for (int level = 0; level < mips; level++)
		{
			for (int y = 0; y < picture.Height; y += 4)
				for (int x = 0; x < picture.Width; x += 4)
				{
					for (int i = 0; i < 16; i++)
					{
						int px = Math.Min(x + i % 4, picture.Width - 1);
						int py = Math.Min(y + i / 4, picture.Height - 1);
						picture.Pixels.AsSpan((py * picture.Width + px) * 4, 4).CopyTo(block[(i * 4)..]);
					}
					output.Clear();
					encode(block, output);
					writer.Write(output);
				}
			if (level + 1 < mips)
				picture = half(picture);
		}
	}

	static Picture Half(Picture source)
	{
		int width = Math.Max(source.Width / 2, 1), height = Math.Max(source.Height / 2, 1);
		var pixels = new byte[width * height * 4];
		Span<int> sum = stackalloc int[4];
		for (int y = 0; y < height; y++)
			for (int x = 0; x < width; x++)
			{
				sum.Clear();
				int weight = 0;
				for (int i = 0; i < 4; i++)
				{
					int px = Math.Min(x * 2 + i % 2, source.Width - 1);
					int py = Math.Min(y * 2 + i / 2, source.Height - 1);
					int at = (py * source.Width + px) * 4;
					// transparent pixels don't take part in the color
					int alpha = source.Pixels[at + 3];
					for (int c = 0; c < 3; c++)
						sum[c] += source.Pixels[at + c] * (alpha + 1);
					sum[3] += alpha;
					weight += alpha + 1;
				}
				for (int c = 0; c < 3; c++)
					pixels[(y * width + x) * 4 + c] = (byte)((sum[c] + weight / 2) / weight);
				pixels[(y * width + x) * 4 + 3] = (byte)((sum[3] + 2) / 4);
			}
		return new Picture(width, height, pixels);
	}

	static Picture HalfNormals(Picture source)
	{
		var result = Half(source);
		for (int at = 0; at < result.Pixels.Length; at += 4)
		{
			float x = result.Pixels[at] / 127.5f - 1, y = result.Pixels[at + 1] / 127.5f - 1, z = result.Pixels[at + 2] / 127.5f - 1;
			float length = MathF.Max(MathF.Sqrt(x * x + y * y + z * z), 1e-4f);
			result.Pixels[at] = (byte)MathF.Round((x / length + 1) * 127.5f);
			result.Pixels[at + 1] = (byte)MathF.Round((y / length + 1) * 127.5f);
			result.Pixels[at + 2] = (byte)MathF.Round((z / length + 1) * 127.5f);
		}
		return result;
	}

	static void EncodeBc5(ReadOnlySpan<byte> block, Span<byte> output)
	{
		EncodeBc4(block, 1, output[..8]);	// first channel of the file: y, stored in green of the source
		EncodeBc4(block, 0, output[8..]);
	}

	static void EncodeBc4(ReadOnlySpan<byte> block, int channel, Span<byte> output)
	{
		int low = 255, high = 0;
		for (int i = 0; i < 16; i++)
		{
			low = Math.Min(low, block[i * 4 + channel]);
			high = Math.Max(high, block[i * 4 + channel]);
		}
		output[0] = (byte)high;
		output[1] = (byte)low;
		if (high == low)
			return;
		ulong bits = 0;
		for (int i = 0; i < 16; i++)
		{
			// steps from high to low; the codes of the two ends are 0 and 1, of the steps between 2 to 7
			int step = ((high - block[i * 4 + channel]) * 7 + (high - low) / 2) / (high - low);
			ulong code = step == 0 ? 0ul : step == 7 ? 1ul : (ulong)(step + 1);
			bits |= code << (i * 3);
		}
		for (int i = 0; i < 6; i++)
			output[2 + i] = (byte)(bits >> (i * 8));
	}

	/// <summary>BC7 with mode 6 only: one line through RGBA with 16 steps.</summary>
	static void EncodeBc7(ReadOnlySpan<byte> block, Span<byte> output)
	{
		Span<float> mean = stackalloc float[4], axis = stackalloc float[4], d = stackalloc float[4];
		for (int i = 0; i < 64; i++)
			mean[i % 4] += block[i] / 16f;
		for (int c = 0; c < 4; c++)
			axis[c] = 1;
		// the main axis of the colors by power iteration
		Span<float> next = stackalloc float[4];
		for (int round = 0; round < 6; round++)
		{
			next.Clear();
			for (int i = 0; i < 16; i++)
			{
				float dot = 0;
				for (int c = 0; c < 4; c++)
				{
					d[c] = block[i * 4 + c] - mean[c];
					dot += d[c] * axis[c];
				}
				for (int c = 0; c < 4; c++)
					next[c] += d[c] * dot;
			}
			float length = MathF.Sqrt(next[0] * next[0] + next[1] * next[1] + next[2] * next[2] + next[3] * next[3]);
			if (length < 1e-3f)
				break;
			for (int c = 0; c < 4; c++)
				axis[c] = next[c] / length;
		}
		float norm = MathF.Sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2] + axis[3] * axis[3]);
		float min = float.MaxValue, max = float.MinValue;
		for (int i = 0; i < 16; i++)
		{
			float dot = 0;
			for (int c = 0; c < 4; c++)
				dot += (block[i * 4 + c] - mean[c]) * axis[c] / norm;
			min = MathF.Min(min, dot);
			max = MathF.Max(max, dot);
		}

		Span<int> end = stackalloc int[8];
		Span<int> low = stackalloc int[2];
		Span<int> value = stackalloc int[4];
		for (int e = 0; e < 2; e++)
		{
			float at = e == 0 ? min : max, best = float.MaxValue;
			for (int p = 0; p < 2; p++)
			{
				float error = 0;
				for (int c = 0; c < 4; c++)
				{
					float wanted = Math.Clamp(mean[c] + axis[c] / norm * at, 0, 255);
					value[c] = Math.Clamp((int)MathF.Round((wanted - p) / 2), 0, 127) * 2 + p;
					error += (value[c] - wanted) * (value[c] - wanted);
				}
				if (error < best)
				{
					best = error;
					low[e] = p;
					value.CopyTo(end[(e * 4)..]);
				}
			}
		}

		Span<int> index = stackalloc int[16];
		for (int i = 0; i < 16; i++)
		{
			int best = int.MaxValue;
			for (int k = 0; k < 16; k++)
			{
				int error = 0;
				for (int c = 0; c < 4; c++)
				{
					int mixed = ((64 - Weights[k]) * end[c] + Weights[k] * end[4 + c] + 32) >> 6;
					error += (mixed - block[i * 4 + c]) * (mixed - block[i * 4 + c]);
				}
				if (error < best)
				{
					best = error;
					index[i] = k;
				}
			}
		}
		// the first index has only three bits
		if (index[0] >= 8)
		{
			for (int c = 0; c < 4; c++)
				(end[c], end[4 + c]) = (end[4 + c], end[c]);
			(low[0], low[1]) = (low[1], low[0]);
			for (int i = 0; i < 16; i++)
				index[i] = 15 - index[i];
		}

		var bits = (UInt128)0x40;
		int position = 7;
		void Put(int value, int count, ref UInt128 target)
		{
			target |= (UInt128)(uint)value << position;
			position += count;
		}
		for (int c = 0; c < 4; c++)
			for (int e = 0; e < 2; e++)
				Put(end[e * 4 + c] >> 1, 7, ref bits);
		Put(low[0], 1, ref bits);
		Put(low[1], 1, ref bits);
		for (int i = 0; i < 16; i++)
			Put(index[i], i == 0 ? 3 : 4, ref bits);
		for (int i = 0; i < 16; i++)
			output[i] = (byte)(bits >> (i * 8));
	}
}
