#version 450
#extension GL_GOOGLE_include_directive : require
#include "mge/post.glsl"

// Dungeon sight: a post pass (after tonemapping, so colours are display-encoded 0..1) that keeps the dungeon
// readable in its darkest corners without flattening the mood:
//   1. a toe lift: a gamma curve that raises dark tones a lot and bright ones barely (pure black stays black),
//      stronger around the hero, so its surroundings read first;
//   2. local detail: an unsharp mask on brightness, only in the dark, so walls, floors and bodies keep their
//      edges where the light falls off;
//   3. a faint tinted floor under the blacks (the stratum's own colour), so silhouettes stand out against it.
//
// Parameters (setPassParams, see AppRender.cpp):
//   params[0]: x = toe lift (0 = off .. 1), y = detail strength, z = extra lift around the hero, w = floor
//   params[1]: xy = the hero on screen (uv, 0..1, top-left origin), z = radius of the hero's area (in screen
//              heights), w = the screen's width / height
//   params[2]: rgb = the floor's tint
float luma(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main() {
    vec3 color = texture(uInput, inUv).rgb;
    float lift = uPost.params[0].x;
    float detail = uPost.params[0].y;
    float heroBoost = uPost.params[0].z;
    float floorAmount = uPost.params[0].w;

    // How close this pixel is to the hero (1 at the hero, 0 past the radius), round on screen
    vec2 toHero = (inUv - uPost.params[1].xy) * vec2(uPost.params[1].w, 1.0);
    float near = 1.0 - smoothstep(0.0, uPost.params[1].z, length(toHero));

    // 2. Local detail: brightness against its blurred surroundings (a small cross of taps)
    vec2 px = uPost.resolution.zw * 2.0;
    float centre = luma(color);
    float around = 0.25 * (luma(texture(uInput, inUv + vec2(px.x, 0.0)).rgb) +
                           luma(texture(uInput, inUv - vec2(px.x, 0.0)).rgb) +
                           luma(texture(uInput, inUv + vec2(0.0, px.y)).rgb) +
                           luma(texture(uInput, inUv - vec2(0.0, px.y)).rgb));
    float darkness = 1.0 - smoothstep(0.0, 0.45, centre); // Only where it's dark
    color += (centre - around) * detail * darkness;
    color = max(color, vec3(0.0));

    // 1. Toe lift: gamma below 1 raises the darks; more near the hero
    float gamma = 1.0 / (1.0 + lift * (0.9 + heroBoost * near));
    color = pow(color, vec3(gamma));

    // 3. The tinted floor, fading out as the colour gets brighter
    color += uPost.params[2].rgb * floorAmount * (1.0 - smoothstep(0.0, 0.25, luma(color)));

    outColor = vec4(color, 1.0);
}
