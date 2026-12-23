A NoiseTexture2D with option to choose a different noise per channel, until 4.
With one channel, it works exactly like the godot's default noise texture, but its faster because multithreading.

The performance is on par between 4 channels texture and godot's implementation.

Its compiled with cmake.
