package jiraf.cc.client.modules.visuals

import jiraf.cc.api.core.module.Category
import jiraf.cc.api.core.module.Module
import jiraf.cc.api.core.setting.BooleanSetting
import jiraf.cc.api.core.setting.ColorSetting
import jiraf.cc.api.core.setting.ModeSetting
import jiraf.cc.api.core.setting.NumberSetting
import jiraf.cc.api.core.setting.parent
import jiraf.cc.api.core.setting.visible
import jiraf.cc.render.vulkan.Vulkan
import jiraf.cc.render.world.hands.HandShaderRenderer
import jiraf.cc.api.util.color.ColorUtil

object ShaderHands : Module("ShaderHands", Category.VISUALS, "Outlined hands with soft glow and optional blurred or mirrored scene fill.") {
    private val outline = BooleanSetting("Обводка").set(true).parent(this)
    private val glow = BooleanSetting("Свечение").set(true).parent(this)
    private val trail = BooleanSetting("Шлейф").set(true).parent(this)
    private val trailMode = ModeSetting("Режим шлейфа", "Обычный", "Энергия").visible { trail.value }.parent(this)
    private val trailLength = NumberSetting("Длина шлейфа").set(0.55f).range(0.2f, 1f).step(0.05f)
        .visible { trail.value }.parent(this)
    private val theme = BooleanSetting("Цвет от темы").set(true).parent(this)
    private val energyColor = BooleanSetting("Цвет энергии от предмета").set(true)
        .visible { trail.value && trailMode.`is`("Энергия") && !theme.value }.parent(this)
    private val energyBrightness = NumberSetting("Яркость энергии").set(1.35f).range(0.5f, 2.5f).step(0.05f)
        .visible { trail.value && trailMode.`is`("Энергия") }.parent(this)
    private val energyMotion = NumberSetting("Движение энергии").set(1f).range(0f, 2f).step(0.05f)
        .visible { trail.value && trailMode.`is`("Энергия") }.parent(this)
    private val energyPulse = NumberSetting("Пульсация энергии").set(1f).range(0f, 2f).step(0.05f)
        .visible { trail.value && trailMode.`is`("Энергия") }.parent(this)
    private val hideOriginal = BooleanSetting("Скрыть оригинал").parent(this)
    private val fill = ModeSetting("Заливка", "Нет", "Блюр", "Зеркало", "Жидкое стекло").parent(this)
    private val opacity = NumberSetting("Плотность заливки").set(0.8f).range(0.1f, 1f).step(0.05f)
        .visible { !fill.`is`("Нет") }.parent(this)
    private val color = ColorSetting("Цвет").set(ColorUtil.rgb(125, 174, 255)).visible { !theme.value }.parent(this)
    private val thickness = NumberSetting("Толщина обводки").set(1.2f).range(0.5f, 3f).step(0.1f)
        .visible { outline.value }.parent(this)
    private val radius = NumberSetting("Радиус свечения").set(12f).range(4f, 24f).step(1f)
        .visible { glow.value }.parent(this)
    private val brightness = NumberSetting("Яркость").set(1.2f).range(0.3f, 2.5f).step(0.1f).parent(this)

    val hasEffects get() = outline.value || glow.value || trail.value || hideOriginal.value || !fill.`is`("Нет")

    val isVisible get() = isEnabled && hasEffects && Vulkan.isActive && mc.level != null && mc.player?.isAlive == true &&
        mc.options.cameraType.isFirstPerson && !mc.gui.hud.isHidden && mc.player?.isSpectator == false

    fun settings() = HandShaderRenderer.Settings(
        when (fill.value) { "Блюр" -> 1; "Зеркало" -> 2; "Жидкое стекло" -> 3; else -> 0 },
        brightness.value, radius.value, thickness.value, opacity.value, if (theme.value) ClickGui.accent else color.value, trailLength.value,
        (if (hideOriginal.value) 1 else 0) or (if (outline.value) 2 else 0) or (if (glow.value) 4 else 0) or
            (if (trail.value) 8 else 0) or (if (trailMode.`is`("Энергия")) 16 else 0),
        energyBrightness.value, energyMotion.value, energyPulse.value, energyColor.value && !theme.value, ClickGui.accent
    )

    override fun onDisable() = HandShaderRenderer.reset()
}
