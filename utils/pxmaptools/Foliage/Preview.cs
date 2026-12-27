using System.Numerics;
using System.Runtime.InteropServices;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input;
using Avalonia.Media;
using Avalonia.Media.Imaging;
using Avalonia.Platform;
using Avalonia.Threading;

namespace PxFoliage;

/// <summary>The rendered scene. Left button turns, right button moves, the wheel zooms.</summary>
public sealed class Preview : Border
{
	readonly Image image = new() { Stretch = Stretch.Fill };
	public readonly Renderer Renderer = new();
	IReadOnlyList<Instance> instances = [];
	float ground = 1024;
	Camera camera = Overview(1024);
	Point pointer;
	bool busy, again;
	public Action<string>? Report;

	public static Camera Overview(float patch) => new() { Target = new Vector3(0, 0, 20), Yaw = MathF.PI / 2, Pitch = 0.3f, Distance = patch * 0.62f };

	public static Camera Single(StudioModel model)
	{
		float size = MathF.Max(model.Height, model.Radius * 2);
		return new() { Target = new Vector3(0, 0, model.Height / 2), Yaw = MathF.PI / 2, Pitch = 0.2f, Distance = size * 1.5f };
	}

	public Preview()
	{
		Child = image;
		Background = Brushes.Black;
		ClipToBounds = true;
		SizeChanged += (_, _) => Draw();
	}

	public void Show(IReadOnlyList<Instance> scene, float groundSize, Camera? view)
	{
		instances = scene;
		ground = groundSize;
		if (view is { } wanted)
			camera = wanted;
		Draw();
	}

	protected override void OnPointerPressed(PointerPressedEventArgs e)
	{
		base.OnPointerPressed(e);
		pointer = e.GetPosition(this);
		e.Pointer.Capture(this);
	}

	protected override void OnPointerReleased(PointerReleasedEventArgs e)
	{
		base.OnPointerReleased(e);
		e.Pointer.Capture(null);
	}

	protected override void OnPointerMoved(PointerEventArgs e)
	{
		base.OnPointerMoved(e);
		var now = e.GetPosition(this);
		float dx = (float)(now.X - pointer.X), dy = (float)(now.Y - pointer.Y);
		var buttons = e.GetCurrentPoint(this).Properties;
		pointer = now;
		if (buttons.IsLeftButtonPressed)
		{
			camera.Yaw -= dx * 0.008f;
			camera.Pitch = Math.Clamp(camera.Pitch + dy * 0.006f, -0.05f, 1.5f);
		}
		else if (buttons.IsRightButtonPressed)
		{
			float step = camera.Distance * 0.0016f;
			var right = new Vector3(MathF.Sin(camera.Yaw), -MathF.Cos(camera.Yaw), 0);
			var forward = new Vector3(MathF.Cos(camera.Yaw), MathF.Sin(camera.Yaw), 0);
			camera.Target += (forward * dy - right * dx) * step;
		}
		else return;
		Draw();
	}

	protected override void OnPointerWheelChanged(PointerWheelEventArgs e)
	{
		base.OnPointerWheelChanged(e);
		camera.Distance = Math.Clamp(camera.Distance * MathF.Pow(0.87f, (float)e.Delta.Y), 12, 20000);
		Draw();
	}

	/// <summary>Renders in the background, changes in between are drawn afterwards.</summary>
	async void Draw()
	{
		if (busy)
		{
			again = true;
			return;
		}
		busy = true;
		do
		{
			again = false;
			int width = Math.Min((int)Bounds.Width, 1600), height = Math.Min((int)Bounds.Height, 1000);
			if (width < 16 || height < 16)
				break;
			var scene = instances;
			var view = camera;
			float size = ground;
			var watch = System.Diagnostics.Stopwatch.StartNew();
			await Task.Run(() => Renderer.Render(width, height, view, scene, size));
			image.Source = ToBitmap(Renderer.Pixels, width, height);
			Report?.Invoke($"{scene.Count} plants, {scene.Sum(p => (long)p.Model.Triangles)} triangles, {watch.ElapsedMilliseconds} ms");
			await Dispatcher.UIThread.InvokeAsync(() => { }, DispatcherPriority.Background);	// let the input through
		}
		while (again);
		busy = false;
	}

	public static WriteableBitmap ToBitmap(uint[] pixels, int width, int height)
	{
		var bitmap = new WriteableBitmap(new PixelSize(width, height), new Avalonia.Vector(96, 96), PixelFormat.Bgra8888, AlphaFormat.Unpremul);
		using var buffer = bitmap.Lock();
		for (int y = 0; y < height; y++)
			Marshal.Copy((int[])(object)pixels, y * width, buffer.Address + y * buffer.RowBytes, width);
		return bitmap;
	}
}
