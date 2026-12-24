/*
   Hyllian's xBR-lv2-noblend Shader

   Copyright (C) 2011-2016 Hyllian - sergiogdb@gmail.com

   Permission is hereby granted, free of charge, to any person obtaining a copy
   of this software and associated documentation files (the "Software"), to deal
   in the Software without restriction, including without limitation the rights
   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
   copies of the Software, and to permit persons to whom the Software is
   furnished to do so, subject to the following conditions:

   The above copyright notice and this permission notice shall be included in
   all copies or substantial portions of the Software.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
   THE SOFTWARE.

   Incorporates some of the ideas from SABR shader. Thanks to Joshua Street.

   Ported from libretro glsl-shaders xbr/shaders/xbr-lv2-noblend.glsl (corner A). Each output pixel is mapped to a
   point in the source and the neighbors are fetched around it, so any size works, and transparent pixels take part.
*/

#include "precision.glsl"

uniform sampler2D source;
uniform ivec2 sourceOrigin; // Top left corner of the part to upscale, nothing outside the part is fetched.
uniform ivec2 sourceSize;
uniform ivec2 targetSize; // At least the size of the part.

out vec4 FragColour;

const float XBR_LV2_COEFFICIENT = 2.0;
const vec3 Y = vec3(0.2126, 0.7152, 0.0722);

vec4 fetch(ivec2 position) {
    return texelFetch(source, sourceOrigin + clamp(position, ivec2(0), sourceSize - 1), 0);
}

// Transparent pixels get a luma no opaque pixel has, so that an edge against transparency is always an edge.
float luma(vec4 color) {
    return dot(color.rgb, Y) * color.a + (1.0 - color.a) * 2.0;
}

vec4 lumas(vec4 a, vec4 b, vec4 c, vec4 d) {
    return vec4(luma(a), luma(b), luma(c), luma(d));
}

vec4 df(vec4 A, vec4 B) {
    return abs(A - B);
}

vec4 diff(vec4 A, vec4 B) {
    return vec4(notEqual(A, B));
}

vec4 wd(vec4 a, vec4 b, vec4 c, vec4 d, vec4 e, vec4 f, vec4 g, vec4 h) {
    return df(a, b) + df(a, c) + df(d, e) + df(d, f) + 4.0 * df(g, h);
}

// First output pixel of a source pixel, the one whose center is at or past the source pixel's edge.
ivec2 firstPixel(ivec2 position) {
    return (2 * targetSize * position + sourceSize - 1) / (2 * sourceSize);
}

// Where output pixels are along a source pixel, spread evenly over it. Two of them are at 1/6 and 5/6, because at 1/4 and
// 3/4 their corner would be right on the line where xBR starts to replace corners.
float place(int index, int count) {
    return count == 2 ? (index == 0 ? 1.0 / 6.0 : 5.0 / 6.0) : (float(index) + 0.5) / float(count);
}

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    ivec2 p = (2 * pixel + 1) * sourceSize / (2 * targetSize);
    ivec2 first = firstPixel(p);
    ivec2 count = firstPixel(p + 1) - first;
    vec2 fp = vec2(place(pixel.x - first.x, count.x), place(pixel.y - first.y, count.y));

    vec4 A1 = fetch(p + ivec2(-1, -2));
    vec4 B1 = fetch(p + ivec2(0, -2));
    vec4 C1 = fetch(p + ivec2(1, -2));
    vec4 A = fetch(p + ivec2(-1, -1));
    vec4 B = fetch(p + ivec2(0, -1));
    vec4 C = fetch(p + ivec2(1, -1));
    vec4 D = fetch(p + ivec2(-1, 0));
    vec4 E = fetch(p);
    vec4 F = fetch(p + ivec2(1, 0));
    vec4 G = fetch(p + ivec2(-1, 1));
    vec4 H = fetch(p + ivec2(0, 1));
    vec4 I = fetch(p + ivec2(1, 1));
    vec4 G5 = fetch(p + ivec2(-1, 2));
    vec4 H5 = fetch(p + ivec2(0, 2));
    vec4 I5 = fetch(p + ivec2(1, 2));
    vec4 A0 = fetch(p + ivec2(-2, -1));
    vec4 D0 = fetch(p + ivec2(-2, 0));
    vec4 G0 = fetch(p + ivec2(-2, 1));
    vec4 C4 = fetch(p + ivec2(2, -1));
    vec4 F4 = fetch(p + ivec2(2, 0));
    vec4 I4 = fetch(p + ivec2(2, 1));

    vec4 b = lumas(B, D, H, F);
    vec4 c = lumas(C, A, G, I);
    vec4 e = lumas(E, E, E, E);
    vec4 d = b.yzwx;
    vec4 f = b.wxyz;
    vec4 g = c.zwxy;
    vec4 h = b.zwxy;
    vec4 i = c.wxyz;

    vec4 i4 = lumas(I4, C1, A0, G5);
    vec4 i5 = lumas(I5, C4, A1, G0);
    vec4 h5 = lumas(H5, F4, B1, D0);
    vec4 f4 = h5.yzwx;

    vec4 Ao = vec4(1.0, -1.0, -1.0, 1.0);
    vec4 Bo = vec4(1.0, 1.0, -1.0, -1.0);
    vec4 Co = vec4(1.5, 0.5, -0.5, 0.5);
    vec4 Ax = vec4(1.0, -1.0, -1.0, 1.0);
    vec4 Bx = vec4(0.5, 2.0, -0.5, -2.0);
    vec4 Cx = vec4(1.0, 1.0, -0.5, 0.0);
    vec4 Ay = vec4(1.0, -1.0, -1.0, 1.0);
    vec4 By = vec4(2.0, 0.5, -2.0, -0.5);
    vec4 Cy = vec4(2.0, 0.0, -1.0, 0.5);

    // These inequations define the line below which interpolation occurs.
    vec4 fx = vec4(greaterThan(Ao * fp.y + Bo * fp.x, Co));
    vec4 fx_l = vec4(greaterThan(Ax * fp.y + Bx * fp.x, Cx));
    vec4 fx_u = vec4(greaterThan(Ay * fp.y + By * fp.x, Cy));

    vec4 irlv1 = diff(e, f) * diff(e, h);
    vec4 irlv2l = diff(e, g) * diff(d, g);
    vec4 irlv2u = diff(e, c) * diff(b, c);

    vec4 wd1 = wd(e, c, g, i, h5, f4, h, f);
    vec4 wd2 = wd(h, d, i5, f, i4, b, e, i);

    vec4 edr = step(wd1 + vec4(0.1), wd2) * step(vec4(0.5), irlv1);
    vec4 edr_l = step(XBR_LV2_COEFFICIENT * df(f, g), df(h, c)) * irlv2l * edr;
    vec4 edr_u = step(XBR_LV2_COEFFICIENT * df(h, c), df(f, g)) * irlv2u * edr;

    bvec4 nc = bvec4(edr * (fx + edr_l * fx_l) + edr_u * fx_u);
    bvec4 px = lessThanEqual(df(e, f), df(e, h));

    vec4 res1 = nc.x ? (px.x ? F : H) : nc.y ? (px.y ? B : F) : nc.z ? (px.z ? D : B) : E;
    vec4 res2 = nc.w ? (px.w ? H : D) : nc.z ? (px.z ? D : B) : nc.y ? (px.y ? B : F) : E;

    vec2 df12 = abs(vec2(luma(res1), luma(res2)) - e.xy);

    FragColour = mix(res1, res2, step(df12.x, df12.y));
}
