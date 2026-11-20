#pragma once
namespace client_gui::hands::shader {
inline constexpr const char* hands_blur=R"GLSL(#version 130

uniform sampler2D Source;

    uniform vec4 Frame;
    uniform vec4 Params;
    uniform vec4 Color;
    uniform vec4 Pass;
    uniform vec4 Time;
    uniform vec4 Energy;
    uniform vec4 Theme;

in vec2 texCoord;
out vec4 fragColor;

void main() {
    vec2 stepSize = Pass.xy / Frame.xy;
    float sigma = max(Pass.z, 0.5);
    int radius = min(int(ceil(sigma * 3.0)), 48);
    float ratio = exp(-0.5 / (sigma * sigma));
    float acceleration = ratio * ratio;
    float previous = 1.0;
    float total = 1.0;
    vec4 value = texture(Source, texCoord);
    for (int i = 1; i <= radius; i += 2) {
        float first = previous * ratio;
        ratio *= acceleration;
        float second = i + 1 <= radius ? first * ratio : 0.0;
        ratio *= acceleration;
        previous = second;
        float weight = first + second;
        float offset = float(i) + second / max(weight, 0.000001);
        value += (texture(Source, texCoord + stepSize * offset) + texture(Source, texCoord - stepSize * offset)) * weight;
        total += weight * 2.0;
    }
    fragColor = value / total;
}
)GLSL";
inline constexpr const char* hands_composite=R"GLSL(#version 130

uniform sampler2D Hands;
uniform sampler2D Bloom;
uniform sampler2D Scene;
uniform sampler2D SceneBlur;
uniform sampler2D WideBloom;
uniform sampler2D Trail;

    uniform vec4 Frame;
    uniform vec4 Params;
    uniform vec4 Color;
    uniform vec4 Pass;
    uniform vec4 Time;
    uniform vec4 Energy;
    uniform vec4 Theme;

in vec2 texCoord;
out vec4 fragColor;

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
)GLSL";
inline constexpr const char* hands_trail=R"GLSL(#version 130

uniform sampler2D Hands;
uniform sampler2D History;

    uniform vec4 Frame;
    uniform vec4 Params;
    uniform vec4 Color;
    uniform vec4 Pass;
    uniform vec4 Time;
    uniform vec4 Energy;
    uniform vec4 Theme;

in vec2 texCoord;
out vec4 fragColor;

vec2 curl(vec2 p, float time) {
    float bend = p.y * 6.0 - time * 0.4;
    float a = p.x * 9.0 + time * 0.65 + cos(bend);
    float b = p.y * 7.0 - time * 0.55;
    float c = p.x * 17.0 - time * 0.3;
    float d = p.y * 12.0 + time * 0.4;
    float dx = 9.0 * cos(a) * sin(b) + 5.95 * cos(c) * cos(d);
    float dy = -6.0 * sin(bend) * cos(a) * sin(b) + 7.0 * sin(a) * cos(b) - 4.2 * sin(c) * sin(d);
    return vec2(dy, -dx) / 20.0;
}

vec4 sampleHistory(vec2 uv) {
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return vec4(0.0);
    return texture(History, uv);
}

void main() {
    float current = texture(Hands, texCoord).a;
    if ((int(Params.z) & 8) == 0) {
        fragColor = vec4(0.0);
        return;
    }
    if (Time.z < 0.5) {
        fragColor = vec4(current, 0.0, 0.0, current);
        return;
    }
    vec4 probe = texture(History, texCoord);
    float age = clamp(1.0 - probe.r / max(probe.a, 0.001), 0.0, 1.0);
    vec2 aspect = vec2(Frame.x / Frame.y, 1.0);
    vec2 velocity = curl(texCoord * aspect, Time.x) * 0.045 * age;
    velocity.y -= 0.008 * age;
    vec2 uv = texCoord - velocity / aspect * Time.y;
    vec2 spread = sqrt(max(Time.y, 0.0) * 60.0) * mix(0.35, 1.1, age) / Frame.xy;
    vec4 previous = sampleHistory(uv) * 0.68;
    previous += sampleHistory(uv + vec2(spread.x, 0.0)) * 0.08;
    previous += sampleHistory(uv - vec2(spread.x, 0.0)) * 0.08;
    previous += sampleHistory(uv + vec2(0.0, spread.y)) * 0.08;
    previous += sampleHistory(uv - vec2(0.0, spread.y)) * 0.08;
    float retention = exp(-Time.y * 3.6 / max(Time.w, 0.1));
    float coverage = max(current, previous.a * retention);
    float heat = max(current, previous.r * retention * exp(-Time.y * 4.5));
    fragColor = vec4(min(heat, coverage), 0.0, 0.0, coverage);
}
)GLSL";
inline constexpr const char* hands_energy=R"GLSL(#version 130

uniform sampler2D History;
uniform sampler2D Bloom;

    uniform vec4 Frame;
    uniform vec4 Params;
    uniform vec4 Color;
    uniform vec4 Pass;
    uniform vec4 Time;
    uniform vec4 Energy;
    uniform vec4 Theme;

in vec2 texCoord;
out vec4 fragColor;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

vec4 sampleHistory(vec2 uv) {
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return vec4(0.0);
    return texture(History, uv);
}

vec4 displacedHistory() {
    if (Time.z < 0.5) return vec4(0.0);
    vec2 pixel = 1.0 / Frame.xy;
    float time = Time.x;
    float delta = Time.y;
    float motion = Energy.y;
    float phase = 6.283185307 * 0.8;
    float sway = (sin(time * phase) - sin((time - delta) * phase)) * 0.018 * motion;
    float rise = 0.035 * motion * delta;
    vec2 p = vec2(texCoord.x, 1.0 - texCoord.y);
    float waveA = sin(p.y * 23.0 - time * 3.2);
    float waveB = sin(p.y * 47.0 + p.x * 13.0 + time * 2.1);
    float grain = hash(floor(p * Frame.xy * 0.12) + floor(time * 12.0));
    float electricFlow = (waveA * 0.65 + waveB * 0.25 + (grain - 0.5) * 0.18) * 0.32 * motion;
    float frameScale = clamp(delta * 60.0, 0.0, 6.0);
    vec2 flow = vec2(sway + electricFlow * pixel.x * 2.2 * frameScale, -rise * (1.0 + p.y));
    vec2 uv = texCoord - flow;
    vec4 history = sampleHistory(uv) * 0.38;
    history += sampleHistory(uv + vec2(pixel.x * 1.4, 0.0)) * 0.17;
    history += sampleHistory(uv - vec2(pixel.x * 1.4, 0.0)) * 0.17;
    history += sampleHistory(uv + vec2(0.0, pixel.y * 1.2)) * 0.12;
    history += sampleHistory(uv - vec2(0.0, pixel.y * 1.2)) * 0.12;
    history += sampleHistory(uv + pixel) * 0.02;
    history += sampleHistory(uv - pixel) * 0.02;
    float fade = 0.048 / max(0.4, Time.w * 1.8);
    float retention = pow(clamp(1.0 - fade, 0.70, 0.999), frameScale);
    vec2 chroma = vec2(pixel.x * (0.7 + abs(waveA) * 0.8), 0.0);
    vec3 spectral = vec3(sampleHistory(uv + chroma).r, history.g, sampleHistory(uv - chroma).b);
    history.rgb = mix(history.rgb, spectral, 0.16);
    history.rgb *= 0.965 + 0.035 * sin(time * 7.0 + p.y * 31.0);
    return history * retention;
}

vec3 saturatedSource(vec4 bloom) {
    vec3 source = bloom.rgb / max(bloom.a, 0.001);
    float maximum = max(source.r, max(source.g, source.b));
    if (maximum > 0.001) source /= maximum;
    float luminance = dot(source, vec3(0.299, 0.587, 0.114));
    return clamp(mix(vec3(luminance), source, 0.5), 0.0, 1.0);
}

vec4 energySource() {
    vec4 bloom = texture(Bloom, texCoord);
    if (bloom.a < 0.001) return vec4(0.0);
    float time = Time.x;
    float exposure = Energy.x;
    float pulseStrength = Energy.z;
    vec2 p = vec2(texCoord.x, 1.0 - texCoord.y);
    float halo = smoothstep(0.002, 0.24, bloom.a);
    float body = smoothstep(0.10, 0.58, bloom.a);
    float core = smoothstep(0.38, 0.92, bloom.a * exposure);
    vec3 baseColor;
    vec3 outerColor;
    if (Energy.w > 0.5) {
        baseColor = saturatedSource(bloom);
        outerColor = mix(baseColor, vec3(0.34, 0.58, 1.0), 0.22);
    } else {
        float gradient = smoothstep(0.18, 0.92, p.y);
        vec3 brightColor = mix(Color.rgb, vec3(1.0), 0.35);
        baseColor = mix(Color.rgb, brightColor, gradient);
        outerColor = mix(brightColor, baseColor, 0.35);
    }
    float filamentA = 0.5 + 0.5 * sin(p.y * 92.0 + sin(p.x * 31.0 - time * 1.7) * 2.2 - time * 8.0);
    float filamentB = 0.5 + 0.5 * sin(p.x * 67.0 - p.y * 29.0 + time * 5.3);
    float filament = pow(max(filamentA, filamentB * 0.82), 7.0) * halo * pulseStrength;
    float pulse = 1.0 + 0.12 * pulseStrength * sin(time * (3.5 + pulseStrength * 2.0) + p.y * 18.0);
    vec3 color = mix(outerColor * 0.68, baseColor * 1.18, body);
    color = mix(color, vec3(1.0), core * 0.72);
    color += mix(baseColor, vec3(0.78, 0.90, 1.0), 0.55) * filament * 0.42;
    float sourceAlpha = clamp((halo * 0.22 + body * 0.38 + core * 0.34 + filament * 0.12) * exposure * pulse, 0.0, 0.94);
    float frameScale = clamp(Time.y * 60.0, 0.0, 6.0);
    float alpha = 1.0 - pow(1.0 - sourceAlpha, frameScale);
    float lightBoost = 1.20 + core * 0.48 + filament * 0.20;
    return vec4(color * alpha * lightBoost, alpha);
}

void main() {
    if ((int(Params.z) & 8) == 0) {
        fragColor = vec4(0.0);
        return;
    }
    vec4 source = energySource();
    fragColor = source + displacedHistory() * (1.0 - source.a);
}
)GLSL";
}
