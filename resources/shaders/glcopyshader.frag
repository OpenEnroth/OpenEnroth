// Copies a texture texel for pixel into the viewport, which has the texture's size.

#include "precision.glsl"

uniform sampler2D source;

out vec4 FragColour;

void main() {
    FragColour = vec4(texelFetch(source, ivec2(gl_FragCoord.xy), 0).rgb, 1.0);
}
