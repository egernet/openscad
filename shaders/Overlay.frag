#version 120

uniform bool stipple;
uniform vec4 viewport;  // x, y, width, height

varying vec4 vColor;
varying vec4 vLineStart;

void main(void) {
  if (stipple) {
    // Emulates glLineStipple(3, 0xAAAA): alternating 3 pixel gaps and dashes,
    // measured along the major axis from the start of the segment.
    vec2 start = viewport.xy + (vLineStart.xy / vLineStart.w * 0.5 + 0.5) * viewport.zw;
    vec2 d = abs(gl_FragCoord.xy - start);
    if (mod(floor(max(d.x, d.y) / 3.0), 2.0) < 0.5) discard;
  }
  gl_FragColor = vColor;
}
