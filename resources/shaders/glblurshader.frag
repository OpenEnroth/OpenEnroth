// One pass of a separable gaussian blur, or with a sigma of zero a plain bilinear copy, from a texture into the
// rectangle the viewport covers.

#include "precision.glsl"

uniform sampler2D source;
uniform vec2 origin; // Bottom left corner of the target rectangle, in pixels of what's drawn into.
uniform vec2 size; // Size of the target rectangle in the same pixels, it maps onto the whole source.
uniform vec2 direction; // One source texel along the blur, in texture coordinates.
uniform float sigma; // In source texels.

out vec4 FragColour;

void main() {
    vec2 uv = (gl_FragCoord.xy - origin) / size;
    if (sigma <= 0.0) {
        FragColour = vec4(texture(source, uv).rgb, 1.0);
        return;
    }

    int radius = int(ceil(3.0 * sigma));
    vec3 sum = vec3(0.0);
    float total = 0.0;
    for (int i = -radius; i <= radius; i++) {
        float weight = exp(-0.5 * float(i * i) / (sigma * sigma));
        sum += texture(source, uv + float(i) * direction).rgb * weight;
        total += weight;
    }
    FragColour = vec4(sum / total, 1.0);
}
