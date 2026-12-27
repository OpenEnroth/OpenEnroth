#include "precision.glsl"

in mat4 colours;
in vec2 texuv;

out vec4 FragColour;

uniform sampler2D texture0;

void main() {
    // Alpha is what the glyph covers, and red, green and blue are the weights of the first three colors in it. What they
    // leave is the weight of the fourth.
    vec4 texel = texture(texture0, texuv);
    FragColour = colours * vec4(texel.rgb, texel.a - texel.r - texel.g - texel.b);
}
