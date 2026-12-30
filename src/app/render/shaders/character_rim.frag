#version 450
#extension GL_GOOGLE_include_directive : require
#define MGE_POST_DEPTH
#include "mge/post.glsl"

// Rim light: a thin edge of light along the upper outline of the hero and the nearest creatures, as if the
// moon stood behind them, so that dark bodies stand out from dark stone. It runs on the linear scene, before
// tonemapping. The outline is where the depth drops away just above or beside a body; walls and props have
// such edges too, so only pixels at a character's place and distance count.
//
// Parameters (setPassParams, see AppAtmosphere.cpp):
//   params[0]: rgb = the light, w = the camera's 1 / tan(fovY / 2)
//   params[1..3]: up to 6 characters of two numbers, each holding two 12-bit values:
//              where the middle of the body is on screen (x, y: -0.5 .. 1.5 over 4095),
//              its distance and half its height (centimetres); 0 = none
vec2 unpack12(float packed) {
    float high = floor(packed / 4096.0);
    return vec2(high, packed - high * 4096.0);
}

void main() {
    vec3 color = texture(uInput, inUv).rgb;
    outColor = vec4(color, 1.0);
    float depth = mgeLinearDepth(inUv);
    float aspect = uPost.resolution.x * uPost.resolution.w;
    float focal = uPost.params[0].w;

    float body = 0.0;
    for (int i = 0; i < 6; ++i) {
        vec4 pair = uPost.params[1 + i / 2];
        vec2 character = (i & 1) == 0 ? pair.xy : pair.zw;
        if (character.y <= 0.0) continue;
        vec2 middle = unpack12(character.x) / 4095.0 * 2.0 - 0.5;
        vec2 size = unpack12(character.y) * 0.01; // Distance, half height
        float radius = size.y * 1.35 * focal * 0.5 / size.x;
        float away = length((inUv - middle) * vec2(aspect, 1.0)) / radius;
        float inDepth = 1.0 - smoothstep(size.y * 0.9, size.y * 1.3, abs(depth - size.x));
        body = max(body, (1.0 - smoothstep(0.85, 1.0, away)) * inDepth);
    }
    if (body <= 0.0) return;

    // The edge is about 3 cm of the body, but never thinner than a pixel and a half
    float width = max(0.03 * focal * 0.5 / depth, 1.5 * uPost.resolution.w);
    float edge = 0.0;
    const vec2 kTowards[3] = vec2[](vec2(0.0, -1.0), vec2(-0.75, -0.65), vec2(0.75, -0.65));
    for (int i = 0; i < 3; ++i) {
        vec2 at = inUv + kTowards[i] * width * vec2(1.0 / aspect, 1.0);
        edge += smoothstep(0.35, 0.8, mgeLinearDepth(at) - depth);
    }
    edge = min(edge * 0.5, 1.0);
    outColor.rgb += uPost.params[0].rgb * edge * body * (0.35 + 2.0 * color);
}
