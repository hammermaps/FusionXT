using System.Numerics;
using System.Text;

namespace PxFoliage;

public sealed class Texture
{
	public int Width, Height;
	public bool Masked;
	public uint[] Pixels = [];	// 0xAARRGGBB
}

public struct Vertex
{
	public Vector3 Position, Normal;
	public float U, V;
}

public sealed class Mesh
{
	public Texture Texture = new();
	public List<Vertex> Triangles = [];	// three per triangle
}

/// <summary>The most detailed level of a Studio model in the first frame, as the renderer shows plants.</summary>
public sealed class StudioModel
{
	const int FlagMasked = 0x0040;
	const int FlagUvCoords = 1 << 31;

	public readonly List<Mesh> Meshes = [];
	public Vector3 Mins = new(float.MaxValue), Maxs = new(float.MinValue);
	public int Triangles => Meshes.Sum(m => m.Triangles.Count) / 3;
	public float Height => Maxs.Z;
	float reach = -1;
	/// <summary>How far the model reaches from its origin, seen from above.</summary>
	public float Reach => reach >= 0 ? reach : reach = Meshes.SelectMany(m => m.Triangles).Select(v => new Vector2(v.Position.X, v.Position.Y).Length()).DefaultIfEmpty(0).Max();
	public float Radius => MathF.Max(MathF.Max(-Mins.X, Maxs.X), MathF.Max(-Mins.Y, Maxs.Y));

	public static StudioModel Load(string path)
	{
		byte[] data = File.ReadAllBytes(path);
		if (data.Length < 244 || Encoding.ASCII.GetString(data, 0, 4) != "IDST" || I(data, 4) != 10)
			throw new InvalidDataException($"{path}: not a Studio model of version 10");

		int numBones = I(data, 140), boneIndex = I(data, 144);
		int numSequences = I(data, 164), sequenceIndex = I(data, 168);
		int numTextures = I(data, 180), textureIndex = I(data, 184);
		int skinIndex = I(data, 200);
		int numBodyParts = I(data, 204), bodyPartIndex = I(data, 208);

		var textures = new Texture[numTextures];
		var flags = new int[numTextures];
		for (int i = 0; i < numTextures; i++)
		{
			int at = textureIndex + i * 80;
			flags[i] = I(data, at + 64);
			textures[i] = ReadTexture(data, I(data, at + 68), I(data, at + 72), I(data, at + 76), (flags[i] & FlagMasked) != 0);
		}

		var bones = new Matrix4x4[numBones];
		int animation = 0;
		if (numSequences > 0 && I(data, sequenceIndex + 156) == 0)	// seqgroup
			animation = I(data, sequenceIndex + 124);
		Span<float> value = stackalloc float[6];
		for (int i = 0; i < numBones; i++)
		{
			int at = boneIndex + i * 112, parent = I(data, at + 32);
			for (int k = 0; k < 6; k++)
			{
				value[k] = F(data, at + 64 + k * 4);
				if (animation <= 0)
					continue;
				int anim = animation + i * 12, offset = BitConverter.ToUInt16(data, anim + k * 2);
				if (offset != 0 && data[anim + offset] > 0)
					value[k] += BitConverter.ToInt16(data, anim + offset + 2) * F(data, at + 88 + k * 4);
			}
			var local = Matrix4x4.CreateRotationX(value[3]) * Matrix4x4.CreateRotationY(value[4]) *
				Matrix4x4.CreateRotationZ(value[5]) * Matrix4x4.CreateTranslation(value[0], value[1], value[2]);
			bones[i] = parent < 0 ? local : local * bones[parent];
		}

		var model = new StudioModel();
		for (int part = 0; part < numBodyParts; part++)
		{
			int at = bodyPartIndex + part * 76;
			if (I(data, at + 64) <= 0)
				continue;
			int sub = I(data, at + 72);	// the first one is the most detailed
			int numMeshes = I(data, sub + 72), meshIndex = I(data, sub + 76);
			int vertexBones = I(data, sub + 84), vertices = I(data, sub + 88);
			int normalBones = I(data, sub + 96), normals = I(data, sub + 100);

			for (int m = 0; m < numMeshes; m++)
			{
				int mesh = meshIndex + m * 20;
				int skin = BitConverter.ToInt16(data, skinIndex + I(data, mesh + 8) * 2);
				var texture = textures[skin];
				var output = new Mesh { Texture = texture };
				int command = I(data, mesh + 4);

				while (true)
				{
					int count = BitConverter.ToInt16(data, command);
					command += 2;
					if (count == 0)
						break;
					bool strip = count > 0;
					Vertex first = default, older = default, last = default;
					for (int j = 0; j < Math.Abs(count); j++, command += 8)
					{
						int v = BitConverter.ToInt16(data, command), n = BitConverter.ToInt16(data, command + 2);
						var vertex = new Vertex
						{
							Position = Vector3.Transform(V(data, vertices + v * 12), bones[data[vertexBones + v]]),
							Normal = Vector3.TransformNormal(V(data, normals + n * 12), bones[data[normalBones + n]]),
						};
						if ((flags[skin] & FlagUvCoords) != 0)
						{
							vertex.U = (float)BitConverter.ToHalf(data, command + 4);
							vertex.V = (float)BitConverter.ToHalf(data, command + 6);
						}
						else
						{
							vertex.U = BitConverter.ToInt16(data, command + 4) / (float)texture.Width;
							vertex.V = BitConverter.ToInt16(data, command + 6) / (float)texture.Height;
						}
						if (j == 0)
							first = vertex;
						if (j >= 2)
						{
							output.Triangles.Add(strip ? older : first);
							output.Triangles.Add(last);
							output.Triangles.Add(vertex);
						}
						older = last;
						last = vertex;
						model.Mins = Vector3.Min(model.Mins, vertex.Position);
						model.Maxs = Vector3.Max(model.Maxs, vertex.Position);
					}
				}
				if (output.Triangles.Count > 0)
					model.Meshes.Add(output);
			}
		}
		return model;
	}

	static Texture ReadTexture(byte[] data, int width, int height, int index, bool masked)
	{
		var texture = new Texture { Width = width, Height = height, Masked = masked, Pixels = new uint[width * height] };
		int palette = index + width * height;
		for (int i = 0; i < texture.Pixels.Length; i++)
		{
			int color = data[index + i], at = palette + color * 3;
			uint alpha = masked && color == 255 ? 0u : 255u;
			texture.Pixels[i] = alpha << 24 | (uint)data[at] << 16 | (uint)data[at + 1] << 8 | data[at + 2];
		}
		return texture;
	}

	static int I(byte[] data, int at) => BitConverter.ToInt32(data, at);
	static float F(byte[] data, int at) => BitConverter.ToSingle(data, at);
	static Vector3 V(byte[] data, int at) => new(F(data, at), F(data, at + 4), F(data, at + 8));
}
