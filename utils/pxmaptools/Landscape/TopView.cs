using System.Numerics;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using PxFoliage;
using PxMapTools;

namespace PxLandscape;

/// <summary>
/// The landscape seen from above. Features are moved with the mouse; the wheel over one of them
/// changes its size, with shift its height.
/// </summary>
public sealed class TopView : Control
{
	const int Pixels = 384;

	Project project = new();
	Ground? ground;
	WriteableBitmap? bitmap;

	/// <summary>"select", "start" or the type of the feature which the next clicks create.</summary>
	public string Tool = "select";
	public int Selected = -1;
	public Action? Selection;
	public Action? Changing;	// before the project is changed
	public Action<bool>? Changed;	// true: the list of features is different
	public Action<string>? Report;

	readonly List<float[]> drawing = [];
	Feature? dragged;
	int draggedPoint = -1;
	bool draggingStart, moved;
	Vector2 grab;

	public TopView()
	{
		Focusable = true;
		ClipToBounds = true;
	}

	static bool IsLine(string type) => type is "range" or "path" or "canyon";

	public void Show(Project shown, Ground built, Looks looks)
	{
		project = shown;
		ground = built;
		var spec = shown.Terrain;
		var colors = new Dictionary<string, Vector3>(StringComparer.OrdinalIgnoreCase);
		var pixels = new uint[Pixels * Pixels];
		var sun = Vector3.Normalize(new Vector3(-0.6f, 0.6f, 0.55f));
		for (int y = 0; y < Pixels; y++)
			for (int x = 0; x < Pixels; x++)
			{
				float wx = spec.Min[0] + (x + 0.5f) / Pixels * spec.Size[0], wy = spec.Min[1] + (1 - (y + 0.5f) / Pixels) * spec.Size[1];
				var terrain = built.Terrain;
				float h = terrain.HeightAt(wx, wy);
				float e = spec.Cell * 0.5f;
				var normal = Vector3.Normalize(new Vector3(terrain.HeightAt(wx - e, wy) - terrain.HeightAt(wx + e, wy), terrain.HeightAt(wx, wy - e) - terrain.HeightAt(wx, wy + e), 2 * e));
				float slope = MathF.Acos(Math.Clamp(normal.Z, 0, 1)) * 180 / MathF.PI;
				string texture = MapWriter.MaterialFor(spec, slope, new Vector3(wx, wy, h)).Texture;
				if (!colors.TryGetValue(texture, out var color))
					colors[texture] = color = looks.Average(texture);
				color *= 0.45f + 0.85f * MathF.Max(0, Vector3.Dot(normal, sun)) + 0.25f * (h - built.Low) / MathF.Max(1, built.High - built.Low);
				if (spec.Water is { } water && h < water.Level)
					color = Vector3.Lerp(color, new Vector3(36, 80, 122), Math.Clamp(0.65f + (water.Level - h) / 600, 0, 0.95f));
				pixels[y * Pixels + x] = 0xFF000000u | (uint)Math.Clamp(color.X, 0, 255) << 16 | (uint)Math.Clamp(color.Y, 0, 255) << 8 | (uint)Math.Clamp(color.Z, 0, 255);
			}
		bitmap = Preview.ToBitmap(pixels, Pixels, Pixels);
		InvalidateVisual();
	}

	Rect MapRect()
	{
		var spec = project.Terrain;
		double scale = Math.Min(Bounds.Width / spec.Size[0], Bounds.Height / spec.Size[1]);
		double w = spec.Size[0] * scale, h = spec.Size[1] * scale;
		return new Rect((Bounds.Width - w) / 2, (Bounds.Height - h) / 2, w, h);
	}

	Point ToScreen(float x, float y)
	{
		var spec = project.Terrain;
		var r = MapRect();
		return new Point(r.X + (x - spec.Min[0]) / spec.Size[0] * r.Width, r.Bottom - (y - spec.Min[1]) / spec.Size[1] * r.Height);
	}

	Vector2 ToWorld(Point p)
	{
		var spec = project.Terrain;
		var r = MapRect();
		return new Vector2(MathF.Round(spec.Min[0] + (float)((p.X - r.X) / r.Width) * spec.Size[0]), MathF.Round(spec.Min[1] + (float)((r.Bottom - p.Y) / r.Height) * spec.Size[1]));
	}

	static bool HasPlace(Feature f) => f.At.Length >= 2 && f.Points.Count == 0 && f.Rect == null && f.Type is "mountain" or "volcano" or "crater" or "mesa" or "flatten";

	public override void Render(DrawingContext context)
	{
		context.FillRectangle(Brushes.Black, new Rect(Bounds.Size));
		if (bitmap == null || ground == null)
			return;
		var map = MapRect();
		context.DrawImage(bitmap, map);
		double scale = map.Width / project.Terrain.Size[0];
		for (int i = 0; i < project.Terrain.Features.Count; i++)
		{
			var f = project.Terrain.Features[i];
			var pen = new Pen(i == Selected ? Brushes.Yellow : new SolidColorBrush(Color.FromArgb(150, 255, 255, 255)), i == Selected ? 2 : 1);
			if (HasPlace(f))
			{
				var at = ToScreen(f.At[0], f.At[1]);
				float ry = f.Radius.Length > 1 ? f.Radius[1] : f.Radius[0];
				context.DrawEllipse(null, pen, at, f.Radius[0] * scale, ry * scale);
				context.DrawEllipse(pen.Brush, null, at, 4, 4);
				context.DrawText(Label(f.Type, pen.Brush!), at + new Point(6, 2));
			}
			else if (f.Points.Count > 0)
				Line(context, pen, f.Points, f.Type);
		}
		if (drawing.Count > 0)
			Line(context, new Pen(Brushes.Cyan, 2), drawing, Tool);
		var start = ToScreen(project.Start[0], project.Start[1]);
		double yaw = project.Start[2] * Math.PI / 180;
		var red = new Pen(Brushes.OrangeRed, 3);
		context.DrawEllipse(Brushes.OrangeRed, null, start, 5, 5);
		context.DrawLine(red, start, start + new Point(Math.Cos(yaw) * 18, -Math.Sin(yaw) * 18));
	}

	static FormattedText Label(string text, IBrush brush) => new(text, System.Globalization.CultureInfo.InvariantCulture, FlowDirection.LeftToRight, Typeface.Default, 11, brush);

	void Line(DrawingContext context, Pen pen, List<float[]> points, string name)
	{
		for (int i = 0; i < points.Count; i++)
		{
			var p = ToScreen(points[i][0], points[i][1]);
			context.DrawEllipse(pen.Brush, null, p, 4, 4);
			if (i > 0)
				context.DrawLine(pen, ToScreen(points[i - 1][0], points[i - 1][1]), p);
		}
		context.DrawText(Label(name, pen.Brush!), ToScreen(points[0][0], points[0][1]) + new Point(6, 2));
	}

	(int feature, int point) Hit(Point p)
	{
		var features = project.Terrain.Features;
		for (int i = features.Count - 1; i >= 0; i--)
		{
			var f = features[i];
			if (HasPlace(f) && Point.Distance(ToScreen(f.At[0], f.At[1]), p) < 12)
				return (i, -1);
			for (int j = 0; j < f.Points.Count; j++)
				if (Point.Distance(ToScreen(f.Points[j][0], f.Points[j][1]), p) < 10)
					return (i, j);
		}
		return (-1, -1);
	}

	/// <summary>Ends a line which is being drawn.</summary>
	public void Finish()
	{
		if (drawing.Count >= 2)
			Add(new Feature { Type = Tool, Points = [.. drawing] });
		drawing.Clear();
		InvalidateVisual();
	}

	void Add(Feature f)
	{
		Changing?.Invoke();
		switch (f.Type)
		{
		case "mountain": f.Radius = [900]; f.Height = 500; f.Rough = 0.6f; f.Scale = 700; break;
		case "volcano": f.Radius = [1400]; f.Height = 700; f.Depth = 300; f.Rough = 0.5f; f.Scale = 700; break;
		case "crater": f.Radius = [700]; f.Depth = 350; f.Height = 70; f.Rough = 0.4f; f.Scale = 1100; break;
		case "mesa": f.Radius = [600]; f.Height = 350; f.Falloff = 420; f.Rough = 0.25f; break;
		case "flatten": f.Radius = [320]; f.Falloff = 300; f.Height = MathF.Round(ground?.Terrain.HeightAt(f.At[0], f.At[1]) ?? 0); break;
		case "range": f.Width = 900; f.Height = 600; f.Rough = 0.6f; f.Scale = 700; break;
		case "canyon": f.Width = 420; f.Depth = 450; f.Falloff = 260; f.Rough = 0.5f; f.Scale = 800; f.Step = 1; f.Amount = 0.6f; break;
		case "path": f.Width = 240; f.Falloff = 320; break;
		}
		// new hills are worn down by the erosion behind them, roads and flat places stay as they are
		var features = project.Terrain.Features;
		int at = f.Type is "path" or "flatten" ? -1 : features.FindIndex(g => g.Type is "erosion" or "smooth" or "path" or "flatten");
		if (at < 0)
			features.Add(f);
		else
			features.Insert(at, f);
		Selected = features.IndexOf(f);
		Changed?.Invoke(true);
	}

	protected override void OnPointerPressed(PointerPressedEventArgs e)
	{
		base.OnPointerPressed(e);
		Focus();
		if (ground == null)
			return;
		var p = e.GetPosition(this);
		var world = ToWorld(p);
		bool right = e.GetCurrentPoint(this).Properties.IsRightButtonPressed;
		if (IsLine(Tool))
		{
			if (right || e.ClickCount > 1)
				Finish();
			else
			{
				drawing.Add([world.X, world.Y]);
				Report?.Invoke($"{Tool}: more points with the left button, the right button ends the line");
				InvalidateVisual();
			}
			return;
		}
		if (right)
			return;
		if (Tool == "start")
		{
			Changing?.Invoke();
			project.Start = [world.X, world.Y, project.Start[2]];
			Changed?.Invoke(false);
			return;
		}
		if (Tool != "select")
		{
			Add(new Feature { Type = Tool, At = [world.X, world.Y] });
			return;
		}
		(int feature, draggedPoint) = Hit(p);
		dragged = feature < 0 ? null : project.Terrain.Features[feature];
		draggingStart = dragged == null && Point.Distance(ToScreen(project.Start[0], project.Start[1]), p) < 10;
		Selected = feature;
		grab = world;
		moved = false;
		Selection?.Invoke();
		InvalidateVisual();
	}

	protected override void OnPointerMoved(PointerEventArgs e)
	{
		base.OnPointerMoved(e);
		if (ground == null)
			return;
		var world = ToWorld(e.GetPosition(this));
		var spec = project.Terrain;
		Report?.Invoke($"x {world.X}  y {world.Y}  height {ground.Terrain.HeightAt(world.X, world.Y):0}");
		if (!e.GetCurrentPoint(this).Properties.IsLeftButtonPressed || (dragged == null && !draggingStart) || (!moved && Vector2.Distance(world, grab) < spec.Size[0] / 200))
			return;
		if (!moved)
			Changing?.Invoke();
		moved = true;
		if (draggingStart)
			project.Start = [world.X, world.Y, project.Start[2]];
		else if (draggedPoint >= 0)
		{
			dragged!.Points[draggedPoint][0] = world.X;
			dragged.Points[draggedPoint][1] = world.Y;
		}
		else
			dragged!.At = [world.X, world.Y];
		InvalidateVisual();
	}

	protected override void OnPointerReleased(PointerReleasedEventArgs e)
	{
		base.OnPointerReleased(e);
		if (moved)
			Changed?.Invoke(false);
		moved = draggingStart = false;
		dragged = null;
	}

	protected override void OnPointerWheelChanged(PointerWheelEventArgs e)
	{
		base.OnPointerWheelChanged(e);
		bool shift = e.KeyModifiers.HasFlag(KeyModifiers.Shift);
		double delta = e.Delta.Y != 0 ? e.Delta.Y : e.Delta.X;	// shift turns the wheel sideways on some systems
		float factor = MathF.Pow(1.1f, (float)delta);
		if (Point.Distance(ToScreen(project.Start[0], project.Start[1]), e.GetPosition(this)) < 10)
		{
			Changing?.Invoke();
			project.Start[2] = (project.Start[2] + (float)delta * 15 + 360) % 360;
			Changed?.Invoke(false);
			return;
		}
		(int feature, _) = Hit(e.GetPosition(this));
		if (feature < 0)
			return;
		Changing?.Invoke();
		var f = project.Terrain.Features[feature];
		Selected = feature;
		if (shift)
		{
			if (f.Type == "canyon")
				f.Depth = MathF.Round(f.Depth * factor);
			else if (f.Type == "crater")
				f.Depth = MathF.Round(f.Depth * factor);
			else if (f.Type == "path")
			{
				int point = Hit(e.GetPosition(this)).point;
				var p = f.Points[point];
				f.Points[point] = [p[0], p[1], MathF.Round((p.Length > 2 ? p[2] : ground!.Terrain.HeightAt(p[0], p[1])) + (float)delta * 16)];
			}
			else if (f.Type == "flatten")
				f.Height = MathF.Round(f.Height + (float)delta * 16);
			else
				f.Height = MathF.Round(f.Height * factor);
		}
		else if (f.Points.Count > 0)
			f.Width = MathF.Round(f.Width * factor);
		else
			f.Radius = [.. f.Radius.Select(r => MathF.Round(r * factor))];
		Selection?.Invoke();
		Changed?.Invoke(false);
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		base.OnKeyDown(e);
		if (e.Key == Key.Enter)
			Finish();
		else if (e.Key == Key.Escape)
		{
			drawing.Clear();
			InvalidateVisual();
		}
		else if (e.Key == Key.Delete && Selected >= 0 && Selected < project.Terrain.Features.Count)
		{
			Changing?.Invoke();
			project.Terrain.Features.RemoveAt(Selected);
			Selected = -1;
			Changed?.Invoke(true);
		}
		else return;
		e.Handled = true;
	}
}
