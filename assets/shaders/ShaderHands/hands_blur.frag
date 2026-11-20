#version 450

layout(set = 0, binding = 0) uniform sampler2D Source;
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
