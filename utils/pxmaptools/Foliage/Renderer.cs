using System.Numerics;

namespace PxFoliage;

/// <summary>Looks at a point from a distance.</summary>
public struct Camera
{
	public Vector3 Target;
	public float Yaw, Pitch, Distance;
}

/// <summary>Small software renderer, so that the preview needs neither the game nor a certain graphics card.</summary>
public sealed class Renderer
{
	const float Near = 4;
	const float FieldOfView = 60;

	/// <summary>Distance at which the haze starts and the distance over which it grows.</summary>
	public float FogStart = 1500, FogRange = 5000;
	/// <summary>The ground square is water, for plants which float.</summary>
	public bool Water;
	public Vector3 Horizon = new(0xA8, 0xBE, 0xCE), Zenith = new(0x4A, 0x7C, 0xC4);

	public int Width { get; private set; }
	public int Height { get; private set; }
	public uint[] Pixels { get; private set; } = [];
	float[] depth = [];	// 1 / distance, larger is nearer

	struct Screen
	{
		public Vector2 A, B, C;
		public float Za, Zb, Zc, Ua, Ub, Uc, Va, Vb, Vc;	// divided by the distance
		public float Light;
		public Texture? Texture;
		public uint Color;
		public int Top, Bottom;
	}

	struct View
	{
		public Vector3 X, Y, Z;	// view coordinates

		public Vector3 Apply(Vector3 eye, Vector3 p)
		{
			p -= eye;
			return new Vector3(Vector3.Dot(p, X), Vector3.Dot(p, Y), Vector3.Dot(p, Z));
		}
	}

	public void Render(int width, int height, Camera camera, IReadOnlyList<Instance> instances, float ground)
	{
		if (width != Width || height != Height)
		{
			Width = width;
			Height = height;
			Pixels = new uint[width * height];
			depth = new float[width * height];
		}

		float cp = MathF.Cos(camera.Pitch), sp = MathF.Sin(camera.Pitch);
		var forward = new Vector3(MathF.Cos(camera.Yaw) * cp, MathF.Sin(camera.Yaw) * cp, -sp);
		var right = Vector3.Normalize(Vector3.Cross(forward, Vector3.UnitZ));
		var view = new View { X = right, Y = Vector3.Cross(right, forward), Z = forward };
		var eye = camera.Target - forward * camera.Distance;
		float focal = width / 2f / MathF.Tan(FieldOfView * MathF.PI / 360);
		var sun = Vector3.Normalize(new Vector3(0.45f, -0.5f, 0.74f));

		var triangles = new List<Screen>(1 << 16);
		Span<Vector3> world = stackalloc Vector3[3];
		Span<Vector3> seen = stackalloc Vector3[3];
		Span<Vector2> uv = stackalloc Vector2[3];

		if (ground > 0)	// tiles, so that the clipping at the eye stays small
		{
			const int tiles = 16;
			float step = ground / tiles;
			for (int y = 0; y < tiles; y++)
			{
				for (int x = 0; x < tiles; x++)
				{
					uint color = ((x + y) & 1) != 0 ? Water ? 0xFF1E5068u : 0xFF3C5A2Au : Water ? 0xFF1C4C63u : 0xFF385426u;
					var a = new Vector3(x * step - ground / 2, y * step - ground / 2, 0);
					for (int half = 0; half < 2; half++)
					{
						world[0] = a;
						world[1] = a + new Vector3(step, half == 0 ? 0 : step, 0);
						world[2] = a + new Vector3(half == 0 ? step : 0, step, 0);
						for (int i = 0; i < 3; i++)
							seen[i] = view.Apply(eye, world[i]);
						uv.Clear();
						Clip(triangles, seen, uv, focal, null, color, 1);
					}
				}
			}
		}

		float tangent = width / 2f / focal;
		foreach (var instance in instances)
		{
			var model = instance.Model;
			var center = view.Apply(eye, instance.Origin + new Vector3(0, 0, model.Height * instance.Scale / 2));
			float reach = MathF.Max(model.Radius, model.Height) * instance.Scale * 1.5f;
			if (center.Z < -reach || MathF.Abs(center.X) > (center.Z + reach) * tangent + reach)
				continue;
			// a plant of less than two pixels is not worth it
			if (center.Z > 0 && reach * focal / center.Z < 2)
				continue;

			float cos = MathF.Cos(instance.Yaw), sin = MathF.Sin(instance.Yaw);
			Vector3 Turn(Vector3 v) => new(v.X * cos - v.Y * sin, v.X * sin + v.Y * cos, v.Z);
			foreach (var mesh in model.Meshes)
			{
				for (int t = 0; t + 2 < mesh.Triangles.Count; t += 3)
				{
					var normal = Vector3.Zero;
					for (int i = 0; i < 3; i++)
					{
						var vertex = mesh.Triangles[t + i];
						world[i] = instance.Origin + Turn(vertex.Position) * instance.Scale;
						normal += vertex.Normal;
						seen[i] = view.Apply(eye, world[i]);
						uv[i] = new Vector2(vertex.U, vertex.V);
					}
					normal = Vector3.Normalize(Turn(normal) + new Vector3(0, 0, 0.001f));
					// leaves let a part of the light through
					float diffuse = mesh.Texture.Masked ? Vector3.Dot(normal, sun) * 0.5f + 0.5f : MathF.Max(0, Vector3.Dot(normal, sun));
					float light = 0.45f + 0.15f * normal.Z + 0.75f * diffuse;
					Clip(triangles, seen, uv, focal, mesh.Texture, 0, light);
				}
			}
		}

		Draw(triangles, forward, right, view.Y, focal);
	}

	void Clip(List<Screen> list, ReadOnlySpan<Vector3> p, ReadOnlySpan<Vector2> uv, float focal, Texture? texture, uint color, float light)
	{
		Span<Vector3> points = stackalloc Vector3[4];
		Span<Vector2> coords = stackalloc Vector2[4];
		int count = 0;
		for (int i = 0; i < 3; i++)
		{
			int j = (i + 1) % 3;
			bool inside = p[i].Z >= Near, next = p[j].Z >= Near;
			if (inside)
			{
				points[count] = p[i];
				coords[count++] = uv[i];
			}
			if (inside != next)
			{
				float t = (Near - p[i].Z) / (p[j].Z - p[i].Z);
				points[count] = Vector3.Lerp(p[i], p[j], t);
				coords[count++] = Vector2.Lerp(uv[i], uv[j], t);
			}
		}

		for (int i = 2; i < count; i++)
		{
			var s = new Screen { Texture = texture, Color = color, Light = light };
			(s.A, s.Za, s.Ua, s.Va) = Project(points[0], coords[0], focal);
			(s.B, s.Zb, s.Ub, s.Vb) = Project(points[i - 1], coords[i - 1], focal);
			(s.C, s.Zc, s.Uc, s.Vc) = Project(points[i], coords[i], focal);
			float minX = MathF.Min(s.A.X, MathF.Min(s.B.X, s.C.X)), maxX = MathF.Max(s.A.X, MathF.Max(s.B.X, s.C.X));
			s.Top = Math.Max(0, (int)MathF.Floor(MathF.Min(s.A.Y, MathF.Min(s.B.Y, s.C.Y))));
			s.Bottom = Math.Min(Height - 1, (int)MathF.Ceiling(MathF.Max(s.A.Y, MathF.Max(s.B.Y, s.C.Y))));
			if (s.Top <= s.Bottom && maxX >= 0 && minX < Width)
				list.Add(s);
		}
	}

	(Vector2, float, float, float) Project(Vector3 p, Vector2 uv, float focal)
	{
		float w = 1 / p.Z;
		return (new Vector2(Width / 2f + p.X * focal * w, Height / 2f - p.Y * focal * w), w, uv.X * w, uv.Y * w);
	}

	void Draw(List<Screen> triangles, Vector3 forward, Vector3 right, Vector3 up, float focal)
	{
		int bands = Math.Max(1, Environment.ProcessorCount);
		var horizon = Horizon;

		Parallel.For(0, bands, band =>
		{
			int top = Height * band / bands, bottom = Height * (band + 1) / bands - 1;
			for (int y = top; y <= bottom; y++)
			{
				var ray = Vector3.Normalize(forward + up * ((Height / 2f - y) / focal));
				var sky = Vector3.Lerp(horizon, Zenith, Math.Clamp(ray.Z * 2.5f, 0, 1));
				Array.Fill(Pixels, Pack(sky), y * Width, Width);
				Array.Clear(depth, y * Width, Width);
			}
			foreach (var s in triangles)
			{
				if (s.Bottom < top || s.Top > bottom)
					continue;
				Fill(s, Math.Max(top, s.Top), Math.Min(bottom, s.Bottom), horizon);
			}
		});
	}

	static uint Pack(Vector3 c) => 0xFF000000u | (uint)Math.Clamp(c.X, 0, 255) << 16 | (uint)Math.Clamp(c.Y, 0, 255) << 8 | (uint)Math.Clamp(c.Z, 0, 255);

	void Fill(in Screen s, int top, int bottom, Vector3 horizon)
	{
		float area = (s.B.X - s.A.X) * (s.C.Y - s.A.Y) - (s.B.Y - s.A.Y) * (s.C.X - s.A.X);
		if (MathF.Abs(area) < 1e-6f)
			return;
		float inverse = 1 / area;
		int left = Math.Max(0, (int)MathF.Floor(MathF.Min(s.A.X, MathF.Min(s.B.X, s.C.X))));
		int rightEdge = Math.Min(Width - 1, (int)MathF.Ceiling(MathF.Max(s.A.X, MathF.Max(s.B.X, s.C.X))));
		var texture = s.Texture;

		for (int y = top; y <= bottom; y++)
		{
			float py = y + 0.5f;
			for (int x = left; x <= rightEdge; x++)
			{
				float px = x + 0.5f;
				float b = ((px - s.A.X) * (s.C.Y - s.A.Y) - (py - s.A.Y) * (s.C.X - s.A.X)) * inverse;
				float c = ((s.B.X - s.A.X) * (py - s.A.Y) - (s.B.Y - s.A.Y) * (px - s.A.X)) * inverse;
				float a = 1 - b - c;
				if (a < -1e-4f || b < -1e-4f || c < -1e-4f)
					continue;
				float w = a * s.Za + b * s.Zb + c * s.Zc;
				int at = y * Width + x;
				if (w <= depth[at])
					continue;

				uint color = s.Color;
				if (texture != null)
				{
					float u = (a * s.Ua + b * s.Ub + c * s.Uc) / w, v = (a * s.Va + b * s.Vb + c * s.Vc) / w;
					int tx = (int)((u - MathF.Floor(u)) * texture.Width), ty = (int)((v - MathF.Floor(v)) * texture.Height);
					color = texture.Pixels[Math.Min(ty, texture.Height - 1) * texture.Width + Math.Min(tx, texture.Width - 1)];
					if (color >> 24 == 0)
						continue;
				}
				depth[at] = w;
				var shaded = new Vector3((color >> 16) & 255, (color >> 8) & 255, color & 255) * s.Light;
				float fog = Math.Clamp((1 / w - FogStart) / FogRange, 0, 0.85f);
				Pixels[at] = Pack(Vector3.Lerp(shaded, horizon, fog));
			}
		}
	}
}
