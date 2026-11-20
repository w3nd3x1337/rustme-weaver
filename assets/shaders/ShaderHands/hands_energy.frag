#version 450

layout(set = 0, binding = 0) uniform sampler2D History;
layout(set = 0, binding = 1) uniform sampler2D Bloom;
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
