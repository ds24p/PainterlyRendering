# Vulkan model-loading handover

The model-loading subsystem is ready for integration with the painterly renderer. The feature branch exports eight WebGL assets, validates their geometry, loads them into indexed CPU meshes, and uploads them for Vulkan preview. The cube remains the default regression fixture. Any of the eight OBJ files can be opened with `--model`, and the Geometry dropdown switches Sphere, Bunny, Teapot, and Quad in one process. The preview renders geometry with the existing color shader. [Build and launch instructions](../VulkanPort/VULKAN_GUIDE.md)

## Architecture

- The exporter uses Three.js 0.66.2 and its legacy JSONLoader, then recomputes sampler-equivalent normals. It retains parsed position indices, triangle order and winding, coordinates, scale, and per-corner UVs. Watertower's 60 zero-area triangles remain in their original positions in the index stream. [Export and validation](../VulkanPort/models/README.md)
- TinyObjLoader v2.0.0rc13 is MIT licensed and pinned to `2945a967c5303b2c8c14174117c45f3302591150`. It parses in double precision before the conversion to float32. The CPU loader keys unified vertices by the full position, normal, and UV index tuple. This preserves seams and normal discontinuities. UV presence is separate from zero UV values. [Dependency and CPU tests](../VulkanPort/ModelLoading/README.md)
- Startup and dropdown selection share the same OBJ-to-Mesh adapter. The GPU buffer stores position, RGB, normal, and UV. Each mesh owns the vertex and index buffers, and each buffer owns its Vulkan allocation. [GPU layout and synchronization](../VulkanPort/VULKAN_GUIDE.md)
- `main.cpp` owns the settings panel and an `std::unordered_map` of persistent `GameObject` values. The selection callback looks up the requested object, uploads its mesh on first use, then activates it after a checked device-idle wait. Each object retains its mesh through `std::unique_ptr<Mesh>`. `Scene` borrows the active object and supplies camera and framing data. A failed load preserves the active selection.
- `VulkanContext` owns renderer state and the ImGui backends and consumes borrowed scene data for each frame. Submission fences and per-image presentation semaphores retain their existing roles. The render loop waits on normal and exceptional exit so the map releases cached meshes before the Vulkan device is destroyed.

## Historical graphical regression

The original review compared `feature/model-loading` at `c65a85b60838b40981778667342109ffbd2cca98` with its base `7785a201bccde5863204c48ccabf2a107d1c2aeb`. The checks below predate the Scene and GameObject refactor.

- Ran `node scripts/export-models.mjs --check` and regenerated all eight assets. All checks passed and pre/post SHA-256 hashes matched byte for byte. Original JS assets, committed OBJ contents, the WebGL algorithm, and Vulkan shaders matched their expected revisions.
- Ran `ctest --test-dir VulkanPort/build/model-loading -C Release --output-on-failure`. All 9 CPU tests passed, including index seams, missing UVs, malformed inputs, and preserved degeneracies.
- Ran `cmake --build VulkanPort/build/gpu-model-preview --config Release` on Windows x64 with MSVC 19.51 and Vulkan SDK 1.4.370. The Release build succeeded.
- Ran the desktop previews sequentially on an NVIDIA GeForce RTX 5060 Laptop GPU with `VK_LAYER_KHRONOS_validation`. The cube and all eight CLI previews produced visible geometry and exited 0. Captured logs confirmed the validation layer loaded and showed no Vulkan validation errors.
- In the cube's process, switched Sphere → Bunny → Teapot → Quad → Sphere. Rotation continued and the edited Ambient setting persisted. Renaming only the staged Teapot copy produced a missing-file diagnostic while Sphere stayed selected and visible. Restoring Teapot and retrying cleared the diagnostic. The restored copy matched the source OBJ hash.

| CLI model | Source positions | Unified vertices | Triangles | Uploaded indices | Path tested |
|---|---:|---:|---:|---:|---|
| Android | 3,312 | 3,312 | 6,464 | 19,392 | Relative from repository root |
| Bunny | 8,708 | 8,708 | 17,400 | 52,200 | Absolute from build directory |
| Lamp | 7,084 | 7,084 | 5,152 | 15,456 | Relative from repository root |
| Pool | 40,610 | 40,610 | 63,648 | 190,944 | Absolute from build directory |
| Quad | 4 | 4 | 2 | 6 | Relative from repository root |
| Sphere | 2,452 | 2,599 | 4,900 | 14,700 | Absolute from build directory |
| Teapot | 6,640 | 6,640 | 12,672 | 38,016 | Relative from repository root |
| Watertower | 3,853 | 3,853 | 2,188 | 6,564 | Absolute from build directory |

The repository-root path tests used an isolated `git archive` copy of the committed source. The build-directory tests also exercised the dropdown's configured asset path independently of the current directory. A missing CLI model returned exit 1 with a path-specific diagnostic.

The isolated source copy produced the same eight OBJ hashes, built the full Release application in a new build directory, and passed all nine CPU tests. It used the existing npm installation through `NODE_PATH` and local CMake overrides. The first parallel MSBuild attempt stalled and was interrupted. The serial retry completed. [Offline reproduction commands](../VulkanPort/VULKAN_GUIDE.md#offline-build)

## PR review follow-up

### Scene and GameObject refactor

Following the pull request review, application-specific logic was separated from Vulkan renderer infrastructure.

- `VulkanContext` was refactored to follow the original architectural structure at `7785a20` as closely as possible.
- A separate `Scene` class manages the active object, camera framing, and rotation.
- Persistent `GameObject` values are stored in an application-level hashmap in `main.cpp`.
- Each `GameObject` owns its GPU mesh through `std::unique_ptr<Mesh>`, following RAII ownership principles.
- GPU meshes are initialized lazily and retained for subsequent activations.
- Geometry selection is handled through an application-level activation callback.
- `VulkanContext` receives borrowed scene data rather than owning application-specific meshes.
- The existing renderer synchronization behavior is preserved.
- `CubeMesh` and `VulkanCommand` were reused without modification.

The agent modification and approval rules in `AGENTS.md` were also strengthened to restrict changes to necessary files, preserve architectural boundaries, and require explicit user approval before modifying existing files.

### Catch2 migration

The CPU suite now uses test-only Catch2 v3.8.1, pinned to commit `2b60af89e23d28eefc081bc930831ee9d45ea58b` and distributed under the Boost Software License 1.0.

The eight asset cases and the fixture case retain their original CTest names, independent OBJ reader, geometry and diagnostic checks, and float32 tolerances.

Catch2 is configured only when testing is enabled. The CMake configuration supports automatic online dependency retrieval and the `FETCHCONTENT_SOURCE_DIR_CATCH2` override for offline builds.

[CPU test commands and dependency pins](../VulkanPort/ModelLoading/README.md)

### Agent verification

For this follow-up:

- All eight deterministic OBJ geometry checks passed.
- All nine migrated Catch2 / CTest cases passed.
- The Windows x64 CPU-only Release build succeeded.
- The full Windows x64 Release `VulkanPort` application target built successfully using local dependency source overrides.
- A separate offline CPU-only configuration with `BUILD_TESTING=OFF` succeeded without configuring Catch2.
- `git diff --check` passed.

The sandboxed GitHub lookup failed due to DNS resolution restrictions. The authorized dependency checkout succeeded, and agent verification used local dependency sources.

The standard online FetchContent path was subsequently verified manually outside the agent sandbox.

### Final manual verification – 2026-12-24

The following checks were performed manually on Windows after the Scene refactor and Catch2 migration.

| Verification | Result |
|---|---|
| Deterministic OBJ geometry validation | PASS – 8/8 |
| Automatic online FetchContent configuration without local dependency overrides | PASS |
| CPU-only Release build | PASS |
| Catch2 / CTest | PASS – 9/9 tests, 100% success |
| Total CTest execution time | 1.92 seconds |
| Full Vulkan Release build | PASS |
| Default cube preview | PASS |
| Sphere, Bunny, Teapot, and Quad previews | PASS |
| Repeated geometry switching | PASS |
| GPU mesh caching and reactivation | PASS |
| Ambient setting persistence | PASS |
| Missing OBJ recovery | PASS |
| Android CLI preview | PASS |
| Vulkan validation | PASS – no reported errors |
| Application shutdown | PASS |

The online dependency configuration was tested using a fresh CPU-only build directory without local FetchContent overrides. CMake configuration completed in 32.1 seconds, the Release build succeeded, and all nine CTest cases passed.

The earlier Vulkan validation results apply to the preview before the Scene refactor. Additional manual graphical regression testing after the Scene refactor confirmed successful cached reactivation, missing-asset recovery, and application shutdown, with no reported Vulkan validation errors.

[Runtime verification instructions](../VulkanPort/VULKAN_GUIDE.md#verify-runtime-switching-on-windows)

## Integration and limitations

- Merge against the application entry point at `VulkanPort/CMakeLists.txt`. Coordinate overlapping changes in `VulkanContext`, `VulkanPipeline`, `Mesh`, and `VulkanSync` with anyone editing render passes or the frame loop. Keep the per-image synchronization rules when adding new passes. CMake configures absolute paths for staged OBJ assets and shaders, so relocating a build requires a new configure. The older nested VkTemplate project is outside the verified build path.
- The preview uses a constant vertex color. Normals and UVs are uploaded and currently unused by the shaders. When a painterly pass consumes them, enable the matching input locations and retain missing-UV behavior. Preserve source topology and triangle order wherever the port relies on WebGL's area-based sampling. A split GPU vertex at a seam should not change how smooth normals are derived or how strokes are assigned in the original algorithm.
- Bounce is disabled pending a simulation implementation. There is no depth buffer. Overlapping front-facing surfaces can overwrite nearer surfaces, and the quad disappears while back-facing. The preview uses a fixed camera and automatic rotation.
- Concurrent-process access violations seen in Milestone 3 remain unresolved. The final regression used one process at a time. GPU allocation failure was not injected and no dedicated leak profiling was performed. Validation results apply to the exercised paths.
- The overall renderer still needs the camera-space position pass, the outline and stroke pass, offscreen PNG output, and verification against deterministic WebGL captures. Full painterly equivalence, pass-level verification, and the SSIM ≥ 0.95 acceptance criterion have not been established. [Project acceptance criteria](../SPEC.md)

## Files and pull request

New branch files include `scripts/export-models.mjs`, the eight OBJ files and export documentation under `VulkanPort/models/`, the CPU loader and tests under `VulkanPort/ModelLoading/`, `External/VkTemplate/ObjPreview.cpp/.hpp`, and `VulkanPort/Rendering/Scene.cpp/.hpp`.

Existing code changes across the feature branch include the Vulkan CMake entry point, `main.cpp`, `Mesh`, `VulkanBuffer`, `VulkanContext`, `VulkanPipeline`, and `VulkanSync`.

The PR review follow-up introduced the Scene and GameObject architecture, migrated the CPU tests to Catch2, updated the technical documentation, and strengthened the agent modification and approval rules.

Generated build artifacts, downloaded dependencies, local runtime settings, and private agent evidence are excluded from version control through `.gitignore`.

**Pull request**

PR #3 – `feature/model-loading` into `master`.

**Suggested title**

Add deterministic OBJ export and Vulkan model previews

**Suggested description**

Exports eight original WebGL models to verified OBJ files and adds a pinned TinyObjLoader CPU path, indexed Vulkan uploads, startup OBJ selection, and synchronized ImGui switching for Sphere, Bunny, Teapot, and Quad.

Following the PR review, scene management was separated from Vulkan renderer infrastructure. Persistent GameObjects retain their own GPU meshes, and geometry selection is handled through an application-level activation callback.

The CPU regression suite was migrated to Catch2 without reducing existing test coverage. Technical documentation and agent modification rules were updated.

All eight deterministic geometry checks, nine CPU tests, the Windows Release build, automatic online dependency configuration for the CPU-only build, and manual graphical regression tests passed. No Vulkan validation errors were reported during the exercised paths.

Painterly passes and image-equivalence acceptance remain follow-on work.

## Session record

Original model-loading implementation session: `01a2a496-ba4f-77f3-8bff-cd0d44bdabcc`.

The configured agent for the original implementation was Codex, based on GPT-6. Exact model version, token usage, and cost are unavailable.

The user approved implementation milestones and independently verified geometry, CPU tests, GPU previews, and runtime switching. Following the PR review, file-specific modification approvals were introduced and applied to the Scene refactor and Catch2 migration.

Final manual verification was completed by Dorota Siciak on 2026-12-24.

The Scene refactor and Catch2 migration were performed without agent-initiated commits, pushes, or merges.
