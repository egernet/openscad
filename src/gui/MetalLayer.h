#pragma once

// Objective-C++ helpers for ANGLEWidget, kept separate from the OpenGL headers.

// Makes the native view (an NSView) layer-hosting with a CAMetalLayer, and returns the layer.
void *createMetalLayer(void *nsview);
// Updates the layer's size and scale to the view's bounds and the given device pixel ratio.
void updateMetalLayer(void *nsview, void *layer, double scale);
