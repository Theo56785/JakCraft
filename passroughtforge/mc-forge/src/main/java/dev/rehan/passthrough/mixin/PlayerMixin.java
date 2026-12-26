package dev.rehan.passthrough.mixin;

import dev.rehan.passthrough.Passthrough;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Player;
import org.objectweb.asm.Opcodes;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/**
 * The host moves the player, so neither side should collide it with blocks: host terrain arrives as barriers
 * that the player can end up inside, and the server would otherwise reject those moves.
 */
@Mixin(Player.class)
abstract class PlayerMixin {
	@Inject(method = "tick", at = @At(value = "FIELD", target = "Lnet/minecraft/world/entity/player/Player;noPhysics:Z", opcode = Opcodes.PUTFIELD, shift = At.Shift.AFTER))
	private void passthrough$ghost(final CallbackInfo ci) {
		        Player local = (Player)(Object)this;
        dev.rehan.passthrough.JakActors.swim(local);
        var speed = local.getAttribute(net.minecraft.world.entity.ai.attributes.Attributes.MOVEMENT_SPEED);
        if (speed != null) {
            var id = dev.rehan.passthrough.SteveMotion.SPEED_ID;
            boolean active = dev.rehan.passthrough.SteveMotion.boost(local.getUUID());
            if (active && speed.getModifier(id) == null) {
                speed.addTransientModifier(new net.minecraft.world.entity.ai.attributes.AttributeModifier(
                    id, "JakCraft walking", dev.rehan.passthrough.SteveMotion.SPEED - 1.0,
                    net.minecraft.world.entity.ai.attributes.AttributeModifier.Operation.MULTIPLY_TOTAL));
            } else if (!active && speed.getModifier(id) != null) {
                speed.removeModifier(id);
            }
        }
        if (Passthrough.active && !dev.rehan.passthrough.SteveMotion.enabled) {
			((Entity) (Object) this).noPhysics = true;
		}
	}
}
