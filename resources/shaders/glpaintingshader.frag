// Draws an image into a rectangle of the window with Catmull-Rom bicubic filtering.

#include "precision.glsl"

uniform sampler2D source;
uniform ivec2 sourceSize;
uniform vec4 rect; // Target rectangle in window pixels: left, bottom, width, height.
uniform vec4 sourceRect; // Part of the source drawn into it, in its pixels: left, top, width, height.

out vec4 FragColour;

vec4 fetch(ivec2 position) {
    vec4 texel = texelFetch(source, clamp(position, ivec2(0), sourceSize - 1), 0);
    return vec4(texel.rgb * texel.a, texel.a); // Premultiplied, so that transparent texels don't darken the edges.
}

vec4 weights(float t) {
    float t2 = t * t;
    float t3 = t2 * t;
    return vec4(-0.5 * t3 + t2 - 0.5 * t,
                1.5 * t3 - 2.5 * t2 + 1.0,
                -1.5 * t3 + 2.0 * t2 + 0.5 * t,
                0.5 * t3 - 0.5 * t2);
}

void main() {
    vec2 local = vec2(gl_FragCoord.x - rect.x, rect.y + rect.w - gl_FragCoord.y); // From the top left corner.
    vec2 s = sourceRect.xy + local * sourceRect.zw / rect.zw - 0.5; // Relative to texel centers.
    ivec2 base = ivec2(floor(s));
    vec2 t = s - floor(s);
    vec4 wx = weights(t.x);
    vec4 wy = weights(t.y);

    vec4 sum = vec4(0.0);
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++)
            sum += fetch(base + ivec2(i - 1, j - 1)) * wx[i] * wy[j];
    FragColour = clamp(sum, 0.0, 1.0);
}
