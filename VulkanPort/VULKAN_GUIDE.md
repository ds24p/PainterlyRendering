# Vulkan setup and rendering guide

The Vulkan application opens a 1280×720 GLFW window with an ImGui settings panel. It previews a rotating colored cube by default or loads a triangle OBJ at startup. The Geometry dropdown can switch the running preview to sphere, bunny, teapot, or quad. The Vulkan classes are in `External/VkTemplate` and the settings model is in `Settings`.

## Project layout

- `main.cpp` owns the settings panel, the geometry activation callback, and the game objects in an `std::unordered_map`.
- `Scene.*` supplies the current game object and preview camera and transform. Each game object owns its own lazily uploaded mesh.
- `External/VkTemplate/VulkanContext.*` owns initialization, the frame loop, and Vulkan object lifetime.
- `External/VkTemplate/VulkanInstance.*`, `VulkanDevice.*`, and `VulkanWindow.*` create the Vulkan instance, GPU device, and GLFW window/surface.
- `External/VkTemplate/VulkanSwapChain.*`, `VulkanFrameBuffer.*`, and `VulkanRenderPass.*` manage the images that are drawn to and presented.
- `External/VkTemplate/VulkanPipeline.*` builds the graphics pipeline from the compiled shaders.
- `External/VkTemplate/VulkanCommand.*` records mesh and ImGui draw commands.
- `External/VkTemplate/ObjPreview.*` adapts [CPU model data](ModelLoading/README.md) to `MeshData`. `CubeMesh.*` supplies the procedural regression fixture.
- `External/VkTemplate/Camera.*` and `Timer.*` provide the view/projection matrices and animation time.
- `Settings/ParametersController.*` stores the painterly settings edited by the ImGui panel.
- `vertex.vert` and `fragment.frag` are GLSL shader sources. CMake compiles them to SPIR-V in the build directory.

## Build dependencies

CMake requires Vulkan, GLFW, and the SDK's `slangc` and `glslc`. It uses installed GLM when available and fetches GLM 1.0.3 otherwise. It fetches Dear ImGui v1.93.1 and builds its GLFW and Vulkan backends. The OBJ loader uses the pinned [TinyObjLoader dependency](ModelLoading/README.md).

For a single-config generator on Linux, run from the repository root with the development dependencies available:

```sh
cmake -S VulkanPort -B VulkanPort/build -DCMAKE_BUILD_TYPE=Release
cmake --build VulkanPort/build
./VulkanPort/build/VulkanPort
```

The first configure needs network access for dependencies without an installed package or a local source override. Tests are enabled by default and add [Catch2 v3.8.1](ModelLoading/README.md). Configure with `-DBUILD_TESTING=OFF` for an application-only build without Catch2 or the CPU test executable.

## Windows startup previews

From the repository root, with the Vulkan SDK, Visual Studio C++ tools, and GLFW available, configure and build in Release. This example uses the repository-local GLFW install documented in the root [README](../README.md).

```powershell
cmake -S VulkanPort -B VulkanPort/build/gpu-model-preview -A x64 "-DCMAKE_PREFIX_PATH=$PWD/VulkanPort/build/deps/glfw-install"
cmake --build VulkanPort/build/gpu-model-preview --config Release
ctest --test-dir VulkanPort/build/gpu-model-preview -C Release --output-on-failure
```

If SDK discovery fails, set `VULKAN_SDK` to the SDK installation. If CMake cannot find a shader compiler, pass its full path using `SLANGC_EXECUTABLE` or `GLSLC_EXECUTABLE` when configuring.

### Offline build

Prepare local copies of TinyObjLoader `v2.0.0rc13`, GLM `1.0.3`, Dear ImGui `v1.93.1`, and Catch2 `v3.8.1` on a connected machine if needed. The [CPU loader guide](ModelLoading/README.md) gives the TinyObjLoader and Catch2 clone commands and exact commit checks. With those source directories and the installed GLFW package under `VulkanPort/build/deps`, use the following commands. Adjust the paths to match where you keep the copies.

```powershell
$deps = (Resolve-Path .\VulkanPort\build\deps).Path
cmake -S VulkanPort -B VulkanPort/build/gpu-model-preview -A x64 `
    "-DCMAKE_PREFIX_PATH=$deps/glfw-install" `
    "-DFETCHCONTENT_SOURCE_DIR_TINYOBJLOADER:PATH=$deps/tinyobjloader-src" `
    "-DFETCHCONTENT_SOURCE_DIR_GLM:PATH=$deps/glm-src" `
    "-DFETCHCONTENT_SOURCE_DIR_IMGUI:PATH=$deps/imgui-src" `
    "-DFETCHCONTENT_SOURCE_DIR_CATCH2:PATH=$deps/catch2-src"
cmake --build VulkanPort/build/gpu-model-preview --config Release
ctest --test-dir VulkanPort/build/gpu-model-preview -C Release --output-on-failure
```

### Standalone lighting verification

With the SDK's `slangc` and the existing Node.js installation on PATH, use the
same dependency configuration as the preview and enable the lighting check.
The test uses the project's pinned Catch2 and needs a Vulkan 1.2 compute device.

```powershell
cmake -S VulkanPort -B VulkanPort/build/gpu-model-preview -DBUILD_TESTING=ON -DPAINTERLY_LIGHTING_CHECK=ON
cmake --build VulkanPort/build/gpu-model-preview --config Release
& .\VulkanPort\build\gpu-model-preview\tests\Release\PainterlyLightingTests.exe '[lighting]'
```

The check compiles the original GLSL lighting functions and the Slang port to
SPIR-V, then dispatches both on the same inputs. It compares diffuse, specular,
summed lighting and tinted stroke RGB, including all 500 saved sphere strokes.
The absolute tolerance of `3e-5` allows float32 rounding differences across
accumulation and the two compiler paths for normalization, reflection and
power. Analytic cases independently check direction, color and camera response.
Off-axis reflection cases change specular intensity and power independently and
check each result against both the original GLSL and its expected red value.

The Vulkan interactive ambient setting stays at `0.2`, and the deterministic
`sphere-v1` ambient stays black. WebGL starts with black ambient even though its
slider shows `0.2`. The slider fires its initial callback before the scene
handler is registered, so the ambient is only applied after the control changes.
Before integrating the stroke pass, the team will decide whether Vulkan should
reproduce that startup behavior or apply its current setting immediately.

### Launch

Close each window before launching the next preview. To enable the SDK validation layer for these launches, first confirm that `vulkaninfo --summary` lists `VK_LAYER_KHRONOS_validation`.

```powershell
$preview = '.\VulkanPort\build\gpu-model-preview\Release\VulkanPort.exe'
$env:VK_INSTANCE_LAYERS = 'VK_LAYER_KHRONOS_validation'
& $preview
foreach ($name in 'android','bunny','lamp','pool','quad','sphere','teapot','watertower') {
    & $preview --model ".\VulkanPort\models\$name.obj"
}
Remove-Item Env:VK_INSTANCE_LAYERS
```

`--model` takes an OBJ path relative to the launch directory or an absolute path. OBJ startup logs report source positions, unified vertices, triangles, indices, and uploaded counts. Android should report UVs absent. The preview shades a constant base color using OBJ normals and uses a bounds-based model matrix to fit the object while preserving its uploaded coordinates. The OBJ preview camera is offset horizontally to leave room for the settings panel.

To try another model, use `--model` with an OBJ in the [supported triangle format](ModelLoading/README.md#input-and-output). Use an absolute OBJ path when launching from the build directory. Adding another bundled dropdown entry requires updating the model lists in CMake and `main.cpp` together. The dropdown resolves its built-in models from the configured build directory regardless of launch directory. A relocated build needs a new configure because the bundled-model and shader paths are configure-time absolute paths.

## Verify runtime switching on Windows

Launch one copy of the Release executable. Use the **Geometry** dropdown to select sphere, bunny, teapot, quad, then sphere again. Keep the same window open throughout. Check that the selected name and silhouette update together and that the rotation continues. Set Border or Ambient to a different value and confirm the setting survives a model switch. Those settings remain editable during the preview. Bounce is visible and disabled because it requires simulation. Launch with no arguments to start at the cube, or with any of the eight OBJ paths to start at that asset. The initial dropdown readout is `Cube` or `Startup OBJ` until a bundled choice succeeds.

CMake stages the four dropdown assets in the build directory's `models` folder. For a recoverable failure test, temporarily rename a **staged copy**. With the validation layer enabled as shown above, run these commands from the repository root:

```powershell
$build = (Resolve-Path .\VulkanPort\build\gpu-model-preview).Path
$staged = Join-Path $build 'models\teapot.obj'
$backup = "$staged.disabled"
if (!(Test-Path -LiteralPath $staged) -or (Test-Path -LiteralPath $backup)) {
    throw 'Expected a staged teapot and no existing backup'
}
Move-Item -LiteralPath $staged -Destination $backup
try {
    & (Join-Path $build 'Release\VulkanPort.exe')
} finally {
    Move-Item -LiteralPath $backup -Destination $staged
}
```

In that window, select bunny, then teapot. The panel should show the missing-file diagnostic while bunny stays selected and visible. Select another valid model to clear the error. Close the window to restore the staged copy. The source OBJ files are outside this procedure.

The application handles a selection during UI frame construction, before image acquisition and fence reset. The callback finds the game object in the map and loads its mesh on first use. After a successful device-idle wait, the scene references that object and the next draw uses its buffers. Returning to a previously activated bundled model reuses its GPU mesh. Check for one `Loaded` log line and multiple `Displaying` lines for that model after switching away and back. A load or upload failure keeps the previous object and selected name. To test missing-file recovery, remove the staged copy before that model's first activation in the process. Switching can briefly stall while files load and graphics work finishes.

## Startup sequence

`VulkanContext::init()` creates objects in dependency order:

1. **Window and surface.** `VulkanWindow` starts GLFW and creates the 1280×720 window. `VulkanInstance` creates a `VkInstance`; GLFW then creates a `VkSurfaceKHR` for that window.
2. **Device and queues.** `VulkanDevice` selects a physical GPU that supports graphics and presentation, creates a logical device, and obtains graphics and present queues. By default it prefers a suitable NVIDIA GPU, falling back to the first suitable GPU if NVIDIA is unavailable. `VulkanContext` can optionally receive an exact preferred device name as its fourth constructor argument; if that name is missing or unsuitable, startup reports an error instead of silently choosing another GPU.
3. **Swapchain.** `VulkanSwapchain` chooses a surface format and present mode, creates swapchain images, and makes an image view for each image.
4. **Render pass and framebuffers.** The render pass describes the color attachment and its clear/present layouts. A framebuffer binds each swapchain image view to that render pass.
5. **Graphics pipeline.** `VulkanPipeline` loads `vert.spv` and `frag.spv`, creates shader modules, defines vertex input and rasterization state, and creates the pipeline layout and graphics pipeline.
6. **Uniform buffers and descriptors.** Two uniform buffers are allocated, one for each frame in flight. Descriptor sets connect each buffer to the vertex shader's uniform block at set 0, binding 0.
7. **Commands, synchronization, and UI.** `VulkanCommand` allocates one command buffer per swapchain image. `VulkanSync` creates per-frame acquire semaphores and fences and per-image render-finished semaphores. The context initializes the ImGui backends. After context construction, the app uploads the startup mesh and initializes the scene before entering the frame loop.

`Mesh` owns the vertex and uint32 index buffers through `std::unique_ptr`. Each `VulkanBuffer` owns its Vulkan buffer and host-visible, coherent allocation. Upload uses map, copy, and unmap. If construction or upload fails, the candidate releases the buffers and allocations it acquired. The context waits for submitted work on both normal and exceptional loop exit. The app then destroys the scene and the map of mesh owners before destroying the renderer and its device.

## What the graphics pipeline does

The pipeline is the fixed configuration Vulkan uses when drawing. Here it contains:

- **Vertex input:** each `Vertex` holds a 3D position, RGB color, normal, and UV. The preview pipeline binds only the inputs consumed by its shader, at locations 0 and 1.
- **Input assembly:** indices are interpreted as independent triangles.
- **Viewport and scissor:** map clip-space output to the swapchain extent and limit drawing to the window.
- **Rasterization:** fills triangles and culls back-facing ones. `CubeMesh` uses counter-clockwise face indices. `Camera::getProjectionMatrix()` flips projection Y for Vulkan, and the pipeline uses `VK_FRONT_FACE_COUNTER_CLOCKWISE` to match the resulting framebuffer winding.
- **Multisampling and color blending:** currently one sample and opaque output.
- **Pipeline layout:** describes the descriptor set layout used for the MVP uniform buffer.

Binding 0 has a 44-byte per-vertex stride with the default GLM build. The implementation uses `offsetof` and `sizeof` to derive offsets and stride.

| Location | Attribute | Vulkan format | Default byte offset |
|---:|---|---|---:|
| 0 | Position | `VK_FORMAT_R32G32B32_SFLOAT` | 0 |
| 1 | RGB color | `VK_FORMAT_R32G32B32_SFLOAT` | 12 |
| 2 | Normal | `VK_FORMAT_R32G32B32_SFLOAT` | 24 |
| 3 | UV | `VK_FORMAT_R32G32_SFLOAT` | 36 |

The vertex shader applies the model, view, and projection transforms:

```text
clip position = projection × view × model × vertex position
```

`model` rotates the geometry around the Y axis and includes the OBJ preview framing transform when applicable. `view` comes from the camera. `projection` is a perspective projection. The Slang vertex shader evaluates lighting in world space for vertices with normals. The fragment shader writes the interpolated color to the color attachment.

## One frame

```mermaid
sequenceDiagram
    participant App as VulkanContext
    participant Sync as VulkanSync
    participant GPU as Graphics queue
    participant Swap as Swapchain
    participant UI as ImGui

    App->>UI: Start UI frame and build settings panel
    App->>Sync: Wait for current frame fence
    App->>Swap: Acquire available image
    App->>App: Update MVP uniform buffer
    App->>App: Record cube draw and ImGui draw data
    App->>GPU: Submit command buffer, waiting on image-available semaphore
    GPU->>Swap: Render into acquired image
    GPU-->>Sync: Signal render-finished semaphore and frame fence
    App->>Swap: Present image, waiting on render-finished semaphore
```

The loop uses two frames in flight so CPU work for a later frame can overlap GPU work for an earlier one. The fence prevents the CPU from reusing per-frame resources before that frame finishes. The image-available semaphore prevents rendering before the swapchain image is ready; the render-finished semaphore prevents presentation before drawing is complete.

The command buffer and render-finished semaphore are selected by acquired swapchain image. Before re-recording a command buffer, the CPU waits for the fence associated with its last submission. Uniform buffers, acquire semaphores, and submission fences are selected by frame slot.

## Main Vulkan concepts in this project

| Concept | Role here |
| --- | --- |
| Instance | Application-level Vulkan connection and extension setup. |
| Physical device | The selected GPU and its supported features/queues. |
| Logical device | The application's handle for creating resources and submitting work to that GPU. |
| Surface | The platform window target supplied by GLFW. |
| Swapchain | Presentable images exchanged with the window system. |
| Image view | A typed view of an image used as a render attachment. |
| Render pass | Declares attachment use and layout transitions for a draw pass. |
| Framebuffer | Connects concrete image views to a render pass. |
| Shader module | SPIR-V code loaded from the generated `.spv` files. |
| Graphics pipeline | Shader stages plus vertex, raster, and output state. |
| Uniform buffer | Per-frame CPU-written matrices read by the vertex shader. |
| Descriptor set | Binds a uniform buffer to the shader binding declared in GLSL. |
| Command buffer | Recorded GPU work: begin render pass, bind pipeline/descriptors/mesh, draw, and render ImGui. |
| Queue | Ordered execution stream for graphics work or presentation. |
| Semaphore | Synchronizes GPU queue operations and image presentation. |
| Fence | Lets the CPU wait for submitted GPU work to finish. |

For example, the optional preference can be supplied when constructing the context:

```cpp
VulkanContext app(1280, 720, "Rotating Vulkan Cube", "NVIDIA GeForce RTX 4070");
```

The name must match the Vulkan physical-device name reported by the driver. Leave out the fourth argument to prefer NVIDIA, with automatic fallback to another suitable GPU.

## Settings and rendering responsibilities

The OBJ preview responds to Ambient, the three Light controls, and Layer 1's
Specular amount and Specular power. To inspect the response, launch the sphere
with `--model VulkanPort/models/sphere.obj`. Lower ambient, reduce the other
keys, and vary one key's longitude, color, and luminance. Adjust the specular
amount and power separately to see highlight strength and width. The startup
cube has no normals and retains its original vertex colors.

The application owns the settings and packs the frame uniform bytes after
processing ImGui edits. The context uploads those bytes using the existing
per-frame uniform buffers and records the draw. The preview has a fixed camera
with model-dependent framing and automatic model rotation.

## Current limits

- The render pass has no depth attachment or depth test. Overlapping front-facing triangles can draw over nearer surfaces in submission order, especially on concave models. Single-sided models such as the quad can disappear during the back-facing part of a rotation.
- The window can be resized, but the swapchain, framebuffers, and pipeline are not recreated after a resize or out-of-date swapchain.
- Vulkan validation is opt-in. The Windows preview commands show how to enable the installed `VK_LAYER_KHRONOS_validation` for the launch.
- ImGui's settings panel is fixed at 500×680 pixels and placed near the upper-left corner.
