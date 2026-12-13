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

ANGLE can be built from source with Google's `depot_tools`
([instructions](https://chromium.googlesource.com/angle/angle/+/main/doc/DevSetup.md)), using
`is_component_build=false` and `angle_enable_metal=true`.

## What changes with `ENABLE_ANGLE`

- The 3D view is an `ANGLEWidget`, which renders into a `CAMetalLayer`, instead of a
  `QOpenGLWidget`.
- Image export and the tests use the `angle` offscreen context provider by default. Another
  provider can be chosen with `OPENSCAD_OFFSCREEN_CONTEXT`, e.g. `cgl`.
- OpenCSG preview is not available yet, as OpenCSG still uses the fixed-function pipeline.
  Preview falls back to Thrown Together mode.

## Testing

```
cd build-angle
ctest -R "^(throwntogether|render-manifold|render-cgal|render-view)" -j
```
