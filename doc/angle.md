# Rendering with ANGLE (Metal on macOS)

OpenSCAD can render with OpenGL ES 3.0 provided by
[ANGLE](https://chromium.googlesource.com/angle/angle), which translates it to Metal on
macOS, instead of using Apple's deprecated OpenGL. This is experimental.

## Building

ANGLE is loaded at runtime, so it is not needed to build OpenSCAD:

```
cmake -B build-angle -DCMAKE_BUILD_TYPE=Release -DEXPERIMENTAL=ON \
      -DENABLE_ANGLE=ON -DANGLE_LIBRARY_DIR=/path/to/angle
cmake --build build-angle -j
```

`ANGLE_LIBRARY_DIR` is a directory containing `libEGL.dylib` and `libGLESv2.dylib`, which are
copied into `OpenSCAD.app/Contents/Frameworks`. Without it, OpenSCAD looks for ANGLE in
`$OPENSCAD_ANGLE_DIR` and the default library search path.

The "ANGLE (macOS)" GitHub Actions workflow (`.github/workflows/angle-macos.yml`) builds ANGLE
for arm64. Start it with `gh workflow run angle-macos.yml` (optionally with
`-f angle_ref=<branch, tag or commit>`), then download the result into `angle-prebuilt/`:

```
scripts/macosx-fetch-angle.sh            # or: scripts/macosx-fetch-angle.sh <dir> <owner/repo>
cmake -B build-angle ... -DENABLE_ANGLE=ON -DANGLE_LIBRARY_DIR=$PWD/angle-prebuilt
```

ANGLE can also be built locally with Google's `depot_tools`
([instructions](https://chromium.googlesource.com/angle/angle/+/main/doc/DevSetup.md)), using the
`gn` arguments of the workflow. This needs tens of GB of disk space.

## What changes with `ENABLE_ANGLE`

- The 3D view is an `ANGLEWidget`, which renders into a `CAMetalLayer`, instead of a
  `QOpenGLWidget`.
- Image export and the tests use the `angle` offscreen context provider by default. Another
  provider can be chosen with `OPENSCAD_OFFSCREEN_CONTEXT`, e.g. `cgl`.
- OpenCSG is built from the `submodules/OpenCSG` submodule (`USE_BUILTIN_OPENCSG`), which points
  to a fork (`egernet/OpenCSG`, branch `gles`) that renders with shaders in OpenGL ES and core
  profile contexts, as stock OpenCSG uses the fixed-function pipeline. Run
  `git submodule update --init submodules/OpenCSG` after cloning. The same applies to
  `ENABLE_GL_CORE_PROFILE`.

## Testing

```
cd build-angle
ctest -R "^(preview|throwntogether|render-manifold|render-cgal|render-view)" -j
```
