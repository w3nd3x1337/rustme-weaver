package jiraf.cc.mixin.render;

import jiraf.cc.client.modules.visuals.ShaderHands;
import jiraf.cc.render.world.hands.HandShaderRenderer;
import net.minecraft.client.DeltaTracker;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.GameRenderer;
import net.minecraft.client.renderer.SubmitNodeStorage;
import net.minecraft.client.renderer.feature.FeatureRenderDispatcher;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.Redirect;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(GameRenderer.class)
public abstract class ShaderHandsMixin {
    @Inject(method = "renderLevel", at = @At("HEAD"))
    private void jiraf$resetHands(DeltaTracker delta, CallbackInfo ci) {
        if (!ShaderHands.INSTANCE.isVisible()) HandShaderRenderer.INSTANCE.reset();
    }

    @Redirect(method = "renderItemInHand", at = @At(value = "INVOKE", target = "Lnet/minecraft/client/renderer/feature/FeatureRenderDispatcher;renderAllFeatures(Lnet/minecraft/client/renderer/SubmitNodeStorage;)V"))
    private void jiraf$shaderHands(FeatureRenderDispatcher dispatcher, SubmitNodeStorage storage) {
        if (!ShaderHands.INSTANCE.isVisible()) {
            dispatcher.renderAllFeatures(storage);
            return;
        }
        HandShaderRenderer.INSTANCE.render(Minecraft.getInstance().gameRenderer.mainRenderTarget(), () -> dispatcher.renderAllFeatures(storage));
    }
}
