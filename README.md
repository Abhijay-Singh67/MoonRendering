# Moon Terrain

A small C++ and OpenGL project for turning a sphere into a textured, three-dimensional lunar surface.

![Textured Moon with directional lighting](<screenshot_20261210_231614.png>)

After working on mountain terrain, I wanted to try something different: taking terrain off a flat grid and wrapping it around a planet. This project builds a sphere from an icosahedron, adds surface relief from a grayscale heightmap, and maps a lunar texture onto it. You can view the whole Moon or fly closer to inspect the surface.

## What I built

- **A custom icosphere mesh:** each subdivision splits a triangle into four, projects the new vertices onto the sphere, and caches shared edge midpoints. The current version uses eight subdivision levels.
- **Heightmap displacement:** spherical coordinates map each surface direction to the grayscale image. Bilinear sampling supplies the height, which adjusts the vertex's distance from the center.
- **Spherical texture mapping:** the fragment shader derives longitude/latitude UV coordinates from the surface position and samples a separate lunar color texture.
- **Surface lighting:** vertex normals, ambient light, and a fixed directional light bring out the relief.
- **An interactive viewer:** a fly camera, shaded/wireframe toggle, and PNG screenshot capture.

This is a heightmap-driven rendering experiment—not a procedural crater generator or a physically calibrated reconstruction of the Moon. The relief comes from the input image, with its strength scaled for visualization.

## A closer look

### The whole surface

A second view of the textured globe, with the lighting revealing the surface detail.

![Full Moon surface view](<screenshot_20261210_231541.png>)

### Down near the terrain

Moving closer makes the displaced geometry much easier to see.

![Close-up shaded lunar terrain](<screenshot_20261210_231747.png>)

### Under the texture

The wireframe view exposes the dense triangle mesh and the shape of the surface depressions.

![Close-up lunar terrain in wireframe](<screenshot_20261210_231742.png>)

## Under the hood

**C++17 · OpenGL 3.3 core · GLFW · GLAD · GLM · stb**

The sphere construction lives in [icosphere.h](<src/icosphere.h>). Image loading, CPU-side displacement, mesh upload, and interaction are handled in [main.cpp](<src/main.cpp>). The [fragment shader](<src/shader.fs>) handles spherical texture lookup and lighting.

The current displacement uses `radius = 1.0 + 0.045 × sampledHeight`, with image values normalized to 0–1. Geometry is prepared on the CPU at startup; OpenGL renders the resulting indexed mesh.

## Controls

| Input | Action |
| --- | --- |
| **W / A / S / D** | Move the camera |
| **Mouse** | Look around |
| **Mouse wheel** | Adjust field of view |
| **Z** | Toggle wireframe |
| **P** | Save a timestamped PNG screenshot |
| **Escape** | Exit |

## Running it

The supplied build setup targets Windows with MinGW-w64 and an OpenGL 3.3-capable GPU/driver. From the project root:

```powershell
New-Item -ItemType Directory -Force build | Out-Null

g++ -std=c++17 -O2 -Iinclude -Llib src/main.cpp src/stb_image.cpp src/glad.c -lglfw3 -lgdi32 -lopengl32 -o build/main.exe

.\build\main.exe
```

Keep `moon_lora_dem.jpg` and `moon_texture.jpg` in the project root, and launch from that directory so the image and shader paths resolve. The larger `moon_albedo.jpg` is not used by the current code.

The lunar texture and heightmap assets are included in the repository and were sourced from [NASA’s website](https://www.nasa.gov/). They provide the surface imagery and height information used by the renderer.

## Credits & license

[LearnOpenGL](https://learnopengl.com/) provided the rendering and camera foundations. GLFW handles the window and input, GLAD loads OpenGL functions, GLM provides the math, and stb handles image loading and screenshots.

**Lunar imagery and heightmap credit: NASA.** The Moon assets were downloaded from NASA’s website; the mesh construction, displacement, texture mapping, and interactive viewer are implemented in this project. This is an independent project, not affiliated with or endorsed by NASA.

Original project code is available under the [MIT License](<LICENSE>). NASA-sourced assets remain subject to their original usage guidelines and any accompanying credits; they are not relicensed under MIT. Third-party libraries retain their own licenses.
