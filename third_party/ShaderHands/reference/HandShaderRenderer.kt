package jiraf.cc.render.world.hands

import com.mojang.blaze3d.GpuFormat
import com.mojang.blaze3d.pipeline.RenderTarget
import com.mojang.blaze3d.pipeline.TextureTarget
import com.mojang.blaze3d.systems.RenderSystem
import com.mojang.blaze3d.vulkan.VulkanConst
import com.mojang.blaze3d.vulkan.VulkanGpuTextureView
import jiraf.cc.api.util.color.ColorUtil
import jiraf.cc.client.modules.visuals.ShaderHands
import jiraf.cc.render.vulkan.Vulkan
import jiraf.cc.render.vulkan.memory.DeviceImage
import jiraf.cc.render.vulkan.pipeline.GraphicsPipeline
import net.minecraft.client.Minecraft
import org.joml.Vector4f
import org.lwjgl.system.MemoryStack
import org.lwjgl.vulkan.KHRDynamicRendering.vkCmdEndRenderingKHR
import org.lwjgl.vulkan.VK10.*
import org.lwjgl.vulkan.VkCommandBuffer
import org.lwjgl.vulkan.VkSamplerCreateInfo
import java.nio.FloatBuffer

object HandShaderRenderer {
    data class Settings(val fill: Int, val brightness: Float, val radius: Float, val thickness: Float,
                        val opacity: Float, val color: Int, val trailLength: Float, val flags: Int,
                        val energyBrightness: Float, val energyMotion: Float, val energyPulse: Float, val energyColor: Boolean,
                        val trailColor: Int)

    private var hands: TextureTarget? = null
    private var scene: TextureTarget? = null
    private var bloom = emptyArray<DeviceImage>()
    private var sceneBlur = emptyArray<DeviceImage>()
    private var history = emptyArray<DeviceImage>()
    private var blurPipeline: GraphicsPipeline? = null
    private var trailPipeline: GraphicsPipeline? = null
    private var energyPipeline: GraphicsPipeline? = null
    private var compositePipeline: GraphicsPipeline? = null
    private var sampler = VK_NULL_HANDLE
    private var width = 0
    private var height = 0
    private var format = 0
    private var freshImages = false
    private var valid = false
    private var lastFrame = 0L
    private var world: Any? = null
    private var selection = 0
    private var historyIndex = 0

    val isReady get() = valid && compositePipeline?.isValid == true

    fun render(target: RenderTarget, draw: Runnable) {
        if (!ShaderHands.isVisible || RenderSystem.outputColorTextureOverride != null || RenderSystem.outputDepthTextureOverride != null) {
            reset()
            draw.run()
            return
        }
        val destination = target.colorTextureView as? VulkanGpuTextureView
        if (destination == null || target.width < 1 || target.height < 1) {
            draw.run()
            return
        }
        val settings = ShaderHands.settings()
        prepare(target, VulkanConst.toVk(destination.texture().format))
        if (blurPipeline?.isValid != true || trailPipeline?.isValid != true || energyPipeline?.isValid != true || compositePipeline?.isValid != true) {
            draw.run()
            return
        }
        val handTarget = hands ?: return
        val sceneTarget = scene ?: return
        val encoder = RenderSystem.getDevice().createCommandEncoder()
        encoder.copyTextureToTexture(target.colorTexture!!, sceneTarget.colorTexture!!, 0, 0, 0, 0, 0, target.width, target.height)
        encoder.clearColorAndDepthTextures(handTarget.colorTexture!!, Vector4f(0f, 0f, 0f, 0f), handTarget.depthTexture!!, 0.0)
        val previousColor = RenderSystem.outputColorTextureOverride
        val previousDepth = RenderSystem.outputDepthTextureOverride
        RenderSystem.outputColorTextureOverride = handTarget.colorTextureView
        RenderSystem.outputDepthTextureOverride = handTarget.depthTextureView
        try {
            draw.run()
        } finally {
            RenderSystem.outputColorTextureOverride = previousColor
            RenderSystem.outputDepthTextureOverride = previousDepth
        }
        val source = handTarget.colorTextureView as VulkanGpuTextureView
        val background = sceneTarget.colorTextureView as VulkanGpuTextureView
        val now = System.nanoTime()
        val level = Minecraft.getInstance().level
        val signature = settings.flags * 4 + settings.fill
        if (world !== level || selection != signature || now - lastFrame > 250_000_000L) valid = false
        world = level
        selection = signature
        val dt = if (lastFrame == 0L) 1f / 60f else ((now - lastFrame) / 1e9f).coerceIn(0f, 0.25f)
        val time = (now % 1_000_000_000_000L) / 1e9f
        lastFrame = now
        Vulkan.record("Jiraf smooth hand glow") { buffer, stack ->
            Vulkan.fullBarrier(buffer, stack)
            if (freshImages) {
                for (image in bloom + sceneBlur + history) image.transition(buffer, stack)
                for (image in history) {
                    Vulkan.beginRendering(buffer, stack, image.view, width, height, VK_ATTACHMENT_LOAD_OP_CLEAR)
                    vkCmdEndRenderingKHR(buffer)
                }
                Vulkan.fullBarrier(buffer, stack)
                freshImages = false
            }
            val narrow = maxOf(settings.radius * 0.11f, 0.5f)
            val wide = maxOf(settings.radius * 0.325f, 1f)
            blur(buffer, stack, source.vkImageView(), bloom[0], parameters(stack, settings, time, dt, 1f, 0f, narrow))
            blur(buffer, stack, bloom[0].view, bloom[1], parameters(stack, settings, time, dt, 0f, 1f, narrow))
            blur(buffer, stack, source.vkImageView(), bloom[0], parameters(stack, settings, time, dt, 1f, 0f, wide))
            blur(buffer, stack, bloom[0].view, bloom[2], parameters(stack, settings, time, dt, 0f, 1f, wide))
            val next = 1 - historyIndex
            if (settings.flags and 8 != 0) {
                val energy = settings.flags and 16 != 0
                val accumulation = if (energy) energyPipeline!! else trailPipeline!!
                Vulkan.beginRendering(buffer, stack, history[next].view, width, height, VK_ATTACHMENT_LOAD_OP_DONT_CARE)
                accumulation.bind(buffer)
                accumulation.bindTexture(buffer, stack, 0, sampler, if (energy) history[historyIndex].view else source.vkImageView())
                accumulation.bindTexture(buffer, stack, 1, sampler, if (energy) bloom[2].view else history[historyIndex].view)
                accumulation.push(buffer, parameters(stack, settings, time, dt))
                vkCmdDraw(buffer, 3, 1, 0, 0)
                vkCmdEndRenderingKHR(buffer)
                Vulkan.fullBarrier(buffer, stack)
            }
            if (settings.fill == 1) {
                blur(buffer, stack, background.vkImageView(), sceneBlur[0], parameters(stack, settings, time, dt, 1f, 0f, 4.5f))
                blur(buffer, stack, sceneBlur[0].view, sceneBlur[1], parameters(stack, settings, time, dt, 0f, 1f, 4.5f))
            }
            Vulkan.beginRendering(buffer, stack, destination.vkImageView(), target.width, target.height, VK_ATTACHMENT_LOAD_OP_LOAD)
            compositePipeline!!.bind(buffer)
            compositePipeline!!.bindTexture(buffer, stack, 0, sampler, source.vkImageView())
            compositePipeline!!.bindTexture(buffer, stack, 1, sampler, bloom[1].view)
            compositePipeline!!.bindTexture(buffer, stack, 2, sampler, background.vkImageView())
            compositePipeline!!.bindTexture(buffer, stack, 3, sampler, if (settings.fill == 1) sceneBlur[1].view else background.vkImageView())
            compositePipeline!!.bindTexture(buffer, stack, 4, sampler, bloom[2].view)
            compositePipeline!!.bindTexture(buffer, stack, 5, sampler, history[next].view)
            compositePipeline!!.push(buffer, parameters(stack, settings, time, dt).put(0, target.width.toFloat()).put(1, target.height.toFloat()))
            vkCmdDraw(buffer, 3, 1, 0, 0)
            vkCmdEndRenderingKHR(buffer)
            Vulkan.fullBarrier(buffer, stack)
            if (settings.flags and 8 != 0) historyIndex = next
        }
        valid = true
    }

    fun reset() {
        valid = false
        lastFrame = 0L
        world = null
    }

    private fun prepare(target: RenderTarget, targetFormat: Int) {
        if (sampler == VK_NULL_HANDLE) MemoryStack.stackPush().use { stack ->
            val info = VkSamplerCreateInfo.calloc(stack).`sType$Default`()
                .magFilter(VK_FILTER_LINEAR).minFilter(VK_FILTER_LINEAR).mipmapMode(VK_SAMPLER_MIPMAP_MODE_NEAREST)
                .addressModeU(VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE).addressModeV(VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE)
                .addressModeW(VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE)
            val result = stack.mallocLong(1)
            Vulkan.check(vkCreateSampler(Vulkan.vk, info, null, result), "create hand shader sampler")
            sampler = result[0]
        }
        if (blurPipeline == null) blurPipeline = GraphicsPipeline("Smooth hand Gaussian blur", "fullscreen.vert", "hands_blur.frag", intArrayOf(), VK_FORMAT_R16G16B16A16_SFLOAT, 112, textures = 1)
        if (trailPipeline == null) trailPipeline = GraphicsPipeline("Hand theme trail", "fullscreen.vert", "hands_trail.frag", intArrayOf(), VK_FORMAT_R16G16B16A16_SFLOAT, 112, textures = 2)
        if (energyPipeline == null) energyPipeline = GraphicsPipeline("Lunaris hand energy", "fullscreen.vert", "hands_energy.frag", intArrayOf(), VK_FORMAT_R16G16B16A16_SFLOAT, 112, textures = 2)
        if (compositePipeline == null || format != targetFormat) {
            compositePipeline?.destroy()
            compositePipeline = GraphicsPipeline("Smooth hand outline and fill", "fullscreen.vert", "hands_composite.frag", intArrayOf(), targetFormat, 112, textures = 6, blend = true)
            scene?.destroyBuffers()
            scene = null
            format = targetFormat
        }
        val handWidth = target.width
        val handHeight = target.height
        if (hands == null) hands = TextureTarget("Jiraf supersampled hands", handWidth, handHeight, true, GpuFormat.RGBA8_UNORM)
        else if (hands!!.width != handWidth || hands!!.height != handHeight) hands!!.resize(handWidth, handHeight)
        if (scene == null) scene = TextureTarget("Jiraf hand background", target.width, target.height, false, target.colorTexture!!.format)
        else if (scene!!.width != target.width || scene!!.height != target.height) scene!!.resize(target.width, target.height)
        val effectWidth = (target.width + 1) / 2
        val effectHeight = (target.height + 1) / 2
        if (width == effectWidth && height == effectHeight) return
        for (image in bloom + sceneBlur + history) image.release()
        val usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT or VK_IMAGE_USAGE_SAMPLED_BIT
        width = effectWidth
        height = effectHeight
        bloom = Array(3) { DeviceImage("Hand smooth glow $it", width, height, VK_FORMAT_R16G16B16A16_SFLOAT, usage) }
        sceneBlur = Array(2) { DeviceImage("Hand full-resolution glass $it", width, height, VK_FORMAT_R16G16B16A16_SFLOAT, usage) }
        history = Array(2) { DeviceImage("Hand trail history $it", width, height, VK_FORMAT_R16G16B16A16_SFLOAT, usage) }
        freshImages = true
        historyIndex = 0
        valid = false
    }

    private fun blur(buffer: VkCommandBuffer, stack: MemoryStack, source: Long, destination: DeviceImage, data: FloatBuffer) {
        Vulkan.beginRendering(buffer, stack, destination.view, width, height, VK_ATTACHMENT_LOAD_OP_DONT_CARE)
        blurPipeline!!.bind(buffer)
        blurPipeline!!.bindTexture(buffer, stack, 0, sampler, source)
        blurPipeline!!.push(buffer, data)
        vkCmdDraw(buffer, 3, 1, 0, 0)
        vkCmdEndRenderingKHR(buffer)
        Vulkan.fullBarrier(buffer, stack)
    }

    private fun parameters(stack: MemoryStack, settings: Settings, time: Float, dt: Float, x: Float = 0f, y: Float = 0f, sigma: Float = 0f): FloatBuffer =
        stack.floats(width.toFloat(), height.toFloat(), settings.radius, settings.thickness,
            settings.brightness, settings.fill.toFloat(), settings.flags.toFloat(), settings.opacity,
            ColorUtil.red(settings.color) / 255f, ColorUtil.green(settings.color) / 255f, ColorUtil.blue(settings.color) / 255f, 1f,
            x, y, sigma, 0f, time, dt, if (valid) 1f else 0f, settings.trailLength,
            settings.energyBrightness, settings.energyMotion, settings.energyPulse, if (settings.energyColor) 1f else 0f,
            ColorUtil.red(settings.trailColor) / 255f, ColorUtil.green(settings.trailColor) / 255f, ColorUtil.blue(settings.trailColor) / 255f, 1f)

    fun destroy() {
        hands?.destroyBuffers()
        scene?.destroyBuffers()
        hands = null
        scene = null
        for (image in bloom + sceneBlur + history) image.destroy()
        bloom = emptyArray()
        sceneBlur = emptyArray()
        history = emptyArray()
        blurPipeline?.destroy()
        trailPipeline?.destroy()
        energyPipeline?.destroy()
        compositePipeline?.destroy()
        blurPipeline = null
        trailPipeline = null
        energyPipeline = null
        compositePipeline = null
        if (sampler != VK_NULL_HANDLE) vkDestroySampler(Vulkan.vk, sampler, null)
        sampler = VK_NULL_HANDLE
        width = 0
        height = 0
        format = 0
        reset()
    }
}
