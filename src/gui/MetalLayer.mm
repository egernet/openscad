#include "gui/MetalLayer.h"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

void *createMetalLayer(void *nsview)
{
  NSView *view = (__bridge NSView *)nsview;
  // Qt manages the view's own layer (and may draw into it), so add ours on top of it.
  view.wantsLayer = YES;
  CAMetalLayer *layer = [CAMetalLayer layer];
  layer.opaque = YES;
  [view.layer addSublayer:layer];
  return (__bridge void *)layer;
}

void updateMetalLayer(void *nsview, void *layer, double scale)
{
  NSView *view = (__bridge NSView *)nsview;
  CAMetalLayer *metalLayer = (__bridge CAMetalLayer *)layer;
  [CATransaction begin];
  [CATransaction setDisableActions:YES];  // No implicit resize animations
  metalLayer.frame = view.bounds;
  metalLayer.contentsScale = scale;
  metalLayer.drawableSize = CGSizeMake(view.bounds.size.width * scale, view.bounds.size.height * scale);
  [CATransaction commit];
}
