# Writing shader packs

Open **Tab → Graphics → Create example pack**. The game selects Sunprint and writes its two editable files beside the executable. Creating another example uses a numbered folder so earlier edits survive. To start from scratch, create a folder such as `shaderpacks/My Look/` and add either or both files below. Open the **Shader pack** list to scan again.

Only load packs you trust. GLSL runs on your GPU. A shader that compiles can still render a blank frame or stall a driver. To disable a pack outside the game, clear `Pack` under `[Shaders]` in `sim_config.ini`.

## What the two files do

| File | When it runs | What it can change |
| --- | --- | --- |
| `material.glsl` | On field terrain, props and upgraded arena scenery, before weather and the final lighting pass | Surface color, texture detail and lighting |
| `post.glsl` with **3D world** | On visible scenery after 3D fog and bloom, before compositing 2D layers | The world behind characters, dialogue, menus and 2D weather overlays |
| `post.glsl` with **Whole screen** | After composing the game viewport, before the touch cursor and Tab menu | The entire game image, including sprites, menus and both displays in dual-screen layouts |

Use GLSL 4.20 core functions. Omit `#version` and `main`. The renderer supplies them and handles alpha, depth, fog, reflections, emission and layer blending. Packs that replace entire vertex or fragment shaders need adapting to these functions. Both files can read `packTime`, elapsed seconds since SDL started. Keep each file between 1 byte and 64 KiB. Use regular files and a single folder name, without paths or symlinks.

### Post-processing

Save this as `post.glsl` for a simple sharpening filter. Set `strength` to zero to compare with the original colors.

```glsl
vec3 packPost(vec3 rgb, vec2 uv, vec2 texel)
{
    const float strength = 0.3;
    vec2 dx = vec2(texel.x, 0.0);
    vec2 dy = vec2(0.0, texel.y);
    vec3 mean = 0.25 * (packSample(uv + dx) + packSample(uv - dx)
                      + packSample(uv + dy) + packSample(uv - dy));
    return clamp(rgb + strength * (rgb - mean), 0.0, 1.0);
}
```

`rgb` is the input color. `uv` runs from the bottom left at (0, 0) to the top right at (1, 1). `texel` is one source pixel in those coordinates, at internal resolution for the world and drawable resolution for the screen. `packSample(uv)` reads the unfiltered input at another point and clamps coordinates at the edges. World samples can include characters drawn as polygons. The renderer skips the post function at those characters' own pixels.

### Materials

Save this as `material.glsl` to give ordinary surfaces two bands of directional light. The early return leaves special materials such as water and glowing lamps alone.

```glsl
vec3 packMaterial(vec3 rgb, vec2 uv, vec3 albedo, vec3 light,
                  vec3 position, vec3 normal, int effect)
{
    if (effect != 0 || length(normal) < 0.5) return rgb;
    float sun = dot(normal, normalize(vec3(-0.45, 0.8, 0.35)));
    return rgb * mix(0.82, 1.05, smoothstep(0.42, 0.47, sun));
}
```

- `rgb` includes the renderer's material shading so far. Starting from this value preserves the existing detail.
- `uv` is the model's texture coordinate. It can repeat. `albedo` is the sampled texture color, white when untextured. `light` is the interpolated vertex color.
- `position` and `normal` describe the surface in world space. The normal faces the camera. Both are zero when the renderer lacks a world transform, including orthographic fields.
- `effect` is the renderer's material mode. Ordinary geometry uses 0, reflective field water uses 27 and upgraded arena scenery uses 30 through 34.

## Reloading and recovery

**Live reload** checks the selected files twice per second. Turn it off and use **Reload now** to apply a batch of edits together. Material changes need a new 3D frame, so resume play if paused. First-time compilation can take a while, especially on software renderers.

If a stage fails to read, compile or link, the entire pack falls back to the built-in programs. Check **Graphics** or `log.txt` for the file and driver message. Save a correction to retry automatically, or use **Reload now**. Removing one file leaves the other stage active. Removing both restores the built-in programs.

The defaults in `sim_config.ini` are

```ini
[Shaders]
Pack=
Target=World
LiveReload=true
```

Set `Pack` to a folder name and `Target` to `World` or `Screen`. Shader selection works independently of LayeredFS.

For a disposable screenshot run, see [scene runs](scene_runs.md).

```sh
python3 tools/scripts/scene.py --shader-pack build_linux/pokeplatinum/shaderpacks/Sunprint \
    --map 3:174:752 --clock 22:00 --wide --shot city=field+20
```

`python3 tools/scripts/test_shader_packs.py --build build_linux` checks the loader and OpenGL programs. Add `--live` to create an example through the menu and check scenery, sprites and the field menu using a temporary copy of save 1.
