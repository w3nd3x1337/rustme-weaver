#version 450

layout(set = 0, binding = 0) uniform sampler2D Hands;
layout(set = 0, binding = 1) uniform sampler2D History;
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
