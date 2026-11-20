#version 450

layout(set = 0, binding = 0) uniform sampler2D Hands;
layout(set = 0, binding = 1) uniform sampler2D Bloom;
layout(set = 0, binding = 2) uniform sampler2D Scene;
layout(set = 0, binding = 3) uniform sampler2D SceneBlur;
layout(set = 0, binding = 4) uniform sampler2D WideBloom;
layout(set = 0, binding = 5) uniform sampler2D Trail;
layout(push_constant) uniform Settings {
    vec4 Frame;
    vec4 Params;
    vec4 Color;
    vec4 Pass;
    vec4 Time;
    vec4 Energy;
    vec4 Theme;
};
layout(location = 0) in vec2 texCoord;
layout(location = 0) out vec4 fragColor;

void main() {
    vec4 hand = texture(Hands, texCoord);
    float mask = hand.a;
    float nearGlow = texture(Bloom, texCoord).a;
    float farGlow = texture(WideBloom, texCoord).a;
    vec4 trailCoverage = texture(Trail, texCoord);
    if (mask < 0.0001 && nearGlow < 0.0001 && farGlow < 0.0001 && trailCoverage.a < 0.0001) discard;
    vec2 pixel = 1.0 / Frame.xy;
    float outer = mask;
    float inner = mask;
    if ((int(Params.z) & 2) != 0 && !(mask > 0.9999 && nearGlow > 0.9999)) for (int i = 0; i < 16; i++) {
        float a = float(i) * 0.392699082;
        float coverage = texture(Hands, texCoord + vec2(cos(a), sin(a)) * pixel * Frame.w).a;
        outer = max(outer, coverage);
        inner = min(inner, coverage);
    }
    int flags = int(Params.z);
    bool hidden = (flags & 1) != 0;
    float edge = (flags & 2) != 0 ? clamp(outer - inner, 0.0, 1.0) : 0.0;
    float halo = (flags & 4) != 0 ? (1.0 - exp(-nearGlow * 1.1 - farGlow * 1.7)) * (1.0 - mask) : 0.0;
    float edgeAlpha = clamp(edge * 0.9 * Params.x, 0.0, 1.0);
    float glowAlpha = clamp(halo * 0.8 * Params.x, 0.0, 0.85);
    vec3 light = mix(Color.rgb, vec3(1.0), edge * 0.4);
    vec3 surface = hand.rgb / max(mask, 0.001);
    float surfaceAlpha = hidden ? 0.0 : mask;
    if (Params.y > 0.5 && mask > 0.0) {
        vec3 glass;
        if (Params.y < 1.5) {
            glass = mix(texture(SceneBlur, texCoord).rgb, Color.rgb, 0.045);
        } else if (Params.y < 2.5) {
            vec2 softPixel = 2.0 / Frame.xy;
            float left = texture(WideBloom, texCoord - vec2(softPixel.x, 0.0)).a;
            float right = texture(WideBloom, texCoord + vec2(softPixel.x, 0.0)).a;
            float top = texture(WideBloom, texCoord - vec2(0.0, softPixel.y)).a;
            float bottom = texture(WideBloom, texCoord + vec2(0.0, softPixel.y)).a;
            vec2 reflected = vec2(1.0 - texCoord.x, texCoord.y) + vec2(right - left, bottom - top) * 0.1;
            glass = texture(Scene, clamp(reflected, pixel, 1.0 - pixel)).rgb;
            float sheen = pow(max(0.0, 1.0 - abs(texCoord.x * 0.8 + texCoord.y - 0.86) * 7.0), 3.0);
            glass = glass * 0.9 + Color.rgb * 0.08 + vec3(sheen * 0.16);
        } else {
            vec2 softPixel = pixel * 4.0;
            vec2 gradient = vec2(
                texture(WideBloom, texCoord + vec2(softPixel.x, 0.0)).a - texture(WideBloom, texCoord - vec2(softPixel.x, 0.0)).a,
                texture(WideBloom, texCoord + vec2(0.0, softPixel.y)).a - texture(WideBloom, texCoord - vec2(0.0, softPixel.y)).a
            );
            vec2 p = texCoord * vec2(Frame.x / Frame.y, 1.0);
            float t = Time.x * 0.45;
            vec2 flow = vec2(sin(p.y * 12.0 + t + sin(p.x * 7.0 - t)), cos(p.x * 10.0 - t + sin(p.y * 6.0 + t)));
            float rim = clamp(length(gradient) * 12.0, 0.0, 1.0);
            vec2 bend = gradient * 0.14 + flow * pixel * 2.5;
            vec2 refracted = clamp(texCoord + bend, pixel * 2.0, 1.0 - pixel * 2.0);
            vec2 dispersion = bend * 0.045;
            glass = vec3(texture(Scene, clamp(refracted + dispersion, pixel, 1.0 - pixel)).r,
                         texture(Scene, refracted).g,
                         texture(Scene, clamp(refracted - dispersion, pixel, 1.0 - pixel)).b);
            vec3 normal = normalize(vec3(-gradient * 18.0 - flow * 0.035, 1.0));
            float fresnel = pow(1.0 - normal.z, 2.0);
            float specular = pow(max(dot(normal, normalize(vec3(-0.5, -0.7, 1.0))), 0.0), 28.0);
            float ribbon = pow(max(1.0 - abs(p.x * 0.6 + p.y - 0.9 + sin(p.y * 5.0 + t) * 0.025) * 12.0, 0.0), 3.0);
            glass = mix(glass, Color.rgb, 0.025 + fresnel * 0.12);
            glass += mix(vec3(1.0), Color.rgb, 0.18) * (rim * 0.14 + specular * 0.28 + ribbon * 0.1);
        }
        surface = hidden ? glass : mix(surface, glass, Params.w);
        surfaceAlpha = hidden ? mask * Params.w : mask;
    }
    vec3 result = surface * surfaceAlpha;
    float alpha = surfaceAlpha;
    result = light * edgeAlpha + result * (1.0 - edgeAlpha);
    alpha = edgeAlpha + alpha * (1.0 - edgeAlpha);
    if ((flags & 8) != 0 && mask < 0.9999) {
        vec4 trace = trailCoverage;
        float traceSoft = trace.a * 0.24;
        for (int i = 0; i < 8; i++) {
            float angle = float(i) * 0.78539816;
            traceSoft += texture(Trail, texCoord + vec2(cos(angle), sin(angle)) * pixel * 3.0).a * 0.095;
        }
        float traceAlpha = (flags & 8) != 0 ? pow(clamp(trace.a, 0.0, 1.0), 1.1) * 0.62 * (1.0 - mask) : 0.0;
        vec3 traceColor = Theme.rgb;
        if ((flags & 16) != 0) {
            vec3 background = texture(Scene, texCoord).rgb;
            vec3 exposure = 1.0 - exp(-max(trace.rgb, vec3(0.0)) * 0.75);
            vec3 energyLight = (flags & 8) != 0 ? exposure * (1.0 - clamp(background, 0.0, 1.0)) * (1.0 - mask) : vec3(0.0);
            result += (energyLight + background * traceAlpha) * (1.0 - alpha);
        } else {
            float age = clamp(1.0 - trace.r / max(trace.a, 0.001), 0.0, 1.0);
            vec2 p = texCoord * vec2(Frame.x / Frame.y, 1.0);
            float bend = sin(p.y * 6.0 - Time.x * 0.4);
            float flow = sin(p.x * 9.0 + bend * 1.7 + Time.x * 0.65) * cos(p.y * 7.0 - Time.x * 0.55);
            float strands = pow(0.5 + 0.5 * sin(p.x * 19.0 + p.y * 11.0 + flow * 3.5 - Time.x * 1.7), 4.0);
            float sheen = (0.92 + flow * 0.06 + strands * 0.16) * (1.0 - age * 0.08);
            traceColor = clamp(Theme.rgb * sheen, 0.0, 1.0);
            result += traceColor * traceAlpha * (1.0 - alpha);
        }
        alpha += traceAlpha * (1.0 - alpha);
        float traceHalo = (flags & 8) != 0 ? max(traceSoft - trace.a, 0.0) * 0.24 * (1.0 - mask) : 0.0;
        result += ((flags & 16) != 0 ? Color.rgb : Theme.rgb) * traceHalo * (1.0 - alpha);
        alpha += traceHalo * (1.0 - alpha);
    }
    result += Color.rgb * glowAlpha * (1.0 - alpha);
    alpha += glowAlpha * (1.0 - alpha);
    float dither = (fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)) * 52.9829189) - 0.5) / 255.0;
    result = max(result + dither * alpha, vec3(0.0));
    if (alpha < 0.0005) discard;
    fragColor = vec4(result, alpha);
}
