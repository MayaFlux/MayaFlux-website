#ifndef RISE_GLSL
#define RISE_GLSL

const vec2 EXTENT = vec2(2.0, 1.125);
const float BRIGHT = 0.35;
const float SWELL = 0.1;

vec2 uv_of(vec2 xz)
{
    return xz / EXTENT + 0.5;
}

float luma_of(sampler2D picture, vec2 uv)
{
    return dot(textureLod(picture, clamp(uv, 0.0, 1.0), 0.0).rgb, vec3(0.299, 0.587, 0.114));
}

float rise(sampler2D picture, vec2 xz)
{
    float height = 0.0;
    if (any(notEqual(influence_list_address, uvec2(0u)))) {
        InfluenceListRef list = InfluenceListRef(influence_list_address);
        float bright = luma_of(picture, uv_of(xz));
        for (uint i = 0u; i < list.count; ++i) {
            InfluenceRecord r = list.records[i];
            float near = pow(clamp(1.0 - length(r.position.xz - xz) / max(r.radius, 1e-4), 0.0, 1.0), 2.0);
            height += near * r.size * (BRIGHT * bright + SWELL);
        }
    }
    return height;
}

#endif
