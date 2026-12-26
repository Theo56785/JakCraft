package dev.rehan.passthrough.mixin;

import dev.rehan.passthrough.WorldBridge;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.level.Explosion;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.Vec3;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.gen.Accessor;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

/** Every server explosion (TNT, creepers, the Wither Storm's flaming skulls, ...) is reported to the host so it can set off its own. */
@Mixin(Explosion.class)
abstract class ExplosionMixin {
	@Accessor("level") public abstract Level passthrough$getLevel();
	@Accessor("x") public abstract double passthrough$getX();
	@Accessor("y") public abstract double passthrough$getY();
	@Accessor("z") public abstract double passthrough$getZ();
	@Accessor("radius") public abstract float passthrough$getRadius();
	@Accessor("source") public abstract Entity passthrough$getSource();

	@Inject(method = "explode()V", at = @At("HEAD"))
	private void passthrough$report(final CallbackInfo ci) {
		if (!this.passthrough$getLevel().isClientSide()) {
			WorldBridge.onExplosion(new Vec3(this.passthrough$getX(), this.passthrough$getY(), this.passthrough$getZ()), this.passthrough$getRadius(),
				this.passthrough$getSource() == null ? "" : BuiltInRegistries.ENTITY_TYPE.getKey(this.passthrough$getSource().getType()).getPath());
		}
	}
}
