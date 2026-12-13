#pragma once

// Objective-C++ helpers for ANGLEWidget, kept separate from the OpenGL headers.

// Adds a CAMetalLayer on top of the native view's (an NSView's) layer, and returns it.
void *createMetalLayer(void *nsview);
// Updates the layer's size and scale to the view's bounds and the given device pixel ratio.
void updateMetalLayer(void *nsview, void *layer, double scale);
