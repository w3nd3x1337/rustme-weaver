#pragma once

#include <algorithm>
#include <cmath>

namespace lunaris::zoom {

enum class Mode { Slider, Scroll };
inline constexpr float kMin = 1.0f;
inline constexpr float kMax = 20.0f;

class Controller {
public:
    void configure(bool enabled, Mode mode, float strength, float smoothing) {
        // Start Scroll from the same strength when enabling or switching modes.
        if (enabled && (!enabled_ || mode != mode_)) scroll_ = strength;
        enabled_ = enabled;
        mode_ = mode;
        strength_ = std::clamp(strength, kMin, kMax);
        scroll_ = std::clamp(scroll_, kMin, kMax);
        smoothing_ = std::clamp(smoothing, 0.0f, 1.0f);
    }

    bool scroll(float steps) {
        if (!enabled_ || mode_ != Mode::Scroll || !std::isfinite(steps) || steps == 0.0f)
            return false;
        scroll_ = std::clamp(scroll_ * std::pow(1.2f, std::clamp(steps, -32.0f, 32.0f)),
                             kMin, kMax);
        return true; // Consume the wheel even at either limit.
    }

    float apply(float fov, float dt) {
        if (!std::isfinite(fov) || fov <= 0.0f || fov >= 3.14159265f) return fov;
        const float target = enabled_ ? (mode_ == Mode::Slider ? strength_ : scroll_) : kMin;
        // Interpolate projection scale, with identical timing at every frame rate.
        const float goal = 1.0f / target;
        const float alpha = smoothing_ <= 0.0f ? 1.0f
            : -std::expm1(-std::max(dt, 0.0f) * 3.0f / smoothing_);
        scale_ += (goal - scale_) * alpha;
        if (std::fabs(scale_ - goal) < 0.00001f) scale_ = goal;
        return scale_ == 1.0f ? fov : 2.0f * std::atan(std::tan(fov * 0.5f) * scale_);
    }

    void resetView() { scale_ = 1.0f; }

private:
    bool enabled_ = false;
    Mode mode_ = Mode::Slider;
    float strength_ = 4.0f;
    float scroll_ = 4.0f;
    float smoothing_ = 0.2f;
    float scale_ = 1.0f;
};

}
