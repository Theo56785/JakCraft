package dev.rehan.passthrough;

import com.google.gson.JsonObject;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.entity.ai.memory.MemoryModuleType;
import net.minecraft.world.entity.ai.memory.MemoryStatus;
import java.util.*;
import java.util.concurrent.*;
import net.minecraft.server.level.ServerLevel;
import net.minecraft.world.entity.*;
import net.minecraft.world.entity.ai.attributes.Attributes;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.projectile.Arrow;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.Vec3;
import net.minecraftforge.registries.*;
import net.minecraftforge.eventbus.api.IEventBus;
import net.minecraftforge.event.entity.EntityAttributeCreationEvent;

// All mutations of the integrated world run on its own server tick.
public final class JakActors {
    static final String ID="passroughtjak";
    static final DeferredRegister<EntityType<?>> TYPES=DeferredRegister.create(ForgeRegistries.ENTITY_TYPES,ID);
    static final Map<String,RegistryObject<EntityType<ProxyEntity>>> people=new HashMap<>();
    static final RegistryObject<EntityType<Bolt>> bolt=TYPES.register("shot",()->EntityType.Builder
        .<Bolt>of(Bolt::new,MobCategory.MISC).sized(.2f,.2f).noSave().noSummon().build(ID+":shot"));
    record Stats(String type,float hp) {}
    static final Map<Integer,Stats> stats=new ConcurrentHashMap<>();
    static final Queue<JsonObject> queue=new ArrayBlockingQueue<>(256);
    static volatile long wet;
    static volatile double surface;

    static void register(IEventBus bus) {
        for(String key:"ashelin ashelin_oasis assault_bombbot assault_citizen_norm assault_crimson_guard assault_flying_turret assault_metalhead_flitter assault_metalhead_grunt assault_metalhead_predator assault_roboguard assault_spydroid barge beast_rider boat_base bomb_bot bombbot bombbot_player bot citizen citizen_chick citizen_enemy citizen_fat citizen_norm civilian des_beast des_beast_2 desert_lizard dig_spider dm_mine_spider dogat dp_bipedal egg_spider enemy evan_test_bike fac_gun_tower_turret fac_gunturret flamer_hover flamer_lava flaming_lava flitter flut_racer flut_wild flying_turret gecko gekko grunt guard_krimzon h_bike_a h_bike_b h_bike_base h_bike_c h_bike_d h_car_a h_car_b h_car_base h_car_c h_glider h_kg_pickup h_sled h_warf haven_civilian hover_enemy htorpedo hvehicle jinx kanga_lizard kg_bombbot kg_grunt kg_hopper kg_robot kg_squad_member manta mantis marauder metal_head metalhead_flitter metalhead_grunt metalhead_predator mh_bat mh_flyer mh_squad_member mh_wasp missile_bot monster_frog nav_enemy needle_fish neo_grenadier neo_juicer neo_wasp nst_cocoon_a rapid_gunner rat robo_hover roboguard roboguard_city saberfish sew_fan sew_laser_guard sew_laser_turret sew_needle_fish sewer_frog spargus_guard spiky_frog spyder spydroid spydroid_orig test_bike tomb_baby_spider v_catapult v_faccar v_fox v_marauder v_marauder_b v_mirage v_rhino v_scorpion v_snake v_toad v_turtle v_x_ride vehicle waster_b wcar_base wcar_snake_base wland_passenger wlander wlander_female wlander_male wvehicle".split(" "))
            people.put(key,TYPES.register(key,()->EntityType.Builder.<ProxyEntity>of(ProxyEntity::new,MobCategory.MISC)
                .sized(.6f,1.8f).noSave().noSummon().clientTrackingRange(10).updateInterval(2).build(ID+":"+key)));
        TYPES.register(bus);
        bus.addListener((EntityAttributeCreationEvent e)->people.values().forEach(t->e.put(t.get(),ProxyEntity.createAttributes().build())));
    }
    static class Client {
        static void install(IEventBus bus){
            bus.addListener((net.minecraftforge.client.event.EntityRenderersEvent.RegisterRenderers e)->{
                people.values().forEach(t->e.registerEntityRenderer(t.get(),net.minecraft.client.renderer.entity.NoopRenderer::new));
                e.registerEntityRenderer(bolt.get(),net.minecraft.client.renderer.entity.NoopRenderer::new);
            });
        }
    }
    static ProxyEntity create(ServerLevel level,int handle){
        Stats row=stats.get(handle);
        var type=row==null?Passthrough.PROXY:people.getOrDefault(row.type(),Passthrough.PROXY);
        return type.get().create(level);
    }
    public static void accept(JsonObject msg){
        switch(msg.get("t").getAsString()){
            case "jakmeta" -> {
                for(var el:msg.getAsJsonArray("actors")){
                    var a=el.getAsJsonArray();
                    int h=a.get(0).getAsInt();
                    if(stats.size()<512 || stats.containsKey(h))
                        stats.put(h,new Stats(a.get(1).getAsString(),a.get(2).getAsFloat()));
                }
            }
            case "jakwater" -> {
                surface=msg.get("y").getAsDouble();
                wet=msg.get("wet").getAsBoolean()?System.nanoTime():0;
            }
            default -> queue.offer(msg);
        }
    }
    // Jak water has no Minecraft fluid blocks. Keep controls and buoyancy
    // on the player, never flood existing buildings or overwrite terrain.
    public static void swim(Player p){
        if(!SteveMotion.enabled || !p.getUUID().equals(SteveMotion.owner) ||
            wet==0 || System.nanoTime()-wet>450000000L || p.isInWater() ||
            p.getAbilities().flying || p.getY()>surface+.6 || p.isPassenger()) return;
        int k=SteveMotion.keys;
        Vec3 axes=new Vec3((k>>2&1)-(k>>3&1),0,(k&1)-(k>>1&1))
            .normalize().yRot(-p.getYRot()*.017453292f);
        double y=(k&16)!=0?.27:(k&32)!=0?-.15:Math.max(-.06,Math.min(.19,(surface-.3-p.getY())*.22+.085));
        p.setDeltaMovement(axes.scale((k&64)!=0?.26:.16).add(0,y,0));
        p.resetFallDistance();
    }
    // Temporary server-side support only across unmeasured seams by real, sampled terrain.
    // Never extrapolate from another temporary block or replace a player build.
    private static final Set<BlockPos> support=new HashSet<>();
    private static final Map<Long,Integer> tops=new HashMap<>();
    static long column(int x,int z){return ((long)x<<32) ^ (z & 0xffffffffL);}
    static void measured(ServerLevel level,int x,int z,int top){
        if(tops.size()>16384)tops.clear();
        tops.put(column(x,z),top);
        support.removeIf(b->b.getX()==x && b.getZ()==z && removeSupport(level,b));
    }
    private static boolean removeSupport(ServerLevel level,BlockPos b){
        if(level.isLoaded(b) && level.getBlockState(b).is(Blocks.BARRIER))
            level.setBlock(b,Blocks.AIR.defaultBlockState(),Block.UPDATE_CLIENTS|Block.UPDATE_KNOWN_SHAPE);
        return true;
    }
    static void clearSupport(ServerLevel level){
        for(BlockPos b:support)removeSupport(level,b);
        support.clear();tops.clear();
    }
    private static void supportFeet(ServerLevel level){
        Player owner=null;
        for(var player:level.players())if(player.getUUID().equals(SteveMotion.owner))owner=player;
        final Player p=owner;
        boolean walking=p!=null && SteveMotion.enabled && !p.isSpectator() && !p.isPassenger()
            && !p.isFallFlying() && !p.getAbilities().flying && !p.isInWater()
            && (wet==0 || System.nanoTime()-wet>450000000L);
        WorldBridge.quietGround(true);
        try{
            support.removeIf(b->(!walking || Math.abs(b.getX()-p.getBlockX())>3 ||
                Math.abs(b.getZ()-p.getBlockZ())>3) && removeSupport(level,b));
            if(!walking)return;
            for(int x=p.getBlockX()-1;x<=p.getBlockX()+1;x++)
            for(int z=p.getBlockZ()-1;z<=p.getBlockZ()+1;z++){
                if(tops.containsKey(column(x,z)))continue;
                int top=Integer.MIN_VALUE,best=6;
                for(int dx=-2;dx<=2;dx++)for(int dz=-2;dz<=2;dz++){
                    int r=dx*dx+dz*dz;
                    if(r>=best)continue;
                    Integer y=tops.get(column(x+dx,z+dz));
                    if(y==null || y+1>p.getY()+.25 || y+1<p.getY()-2.5)continue;
                    best=r; top=y;
                }
                if(best==6)continue;
                var b=new BlockPos(x,top,z);
                if(level.isLoaded(b) && level.getBlockState(b).isAir() &&
                   level.setBlock(b,Blocks.BARRIER.defaultBlockState(),Block.UPDATE_CLIENTS|Block.UPDATE_KNOWN_SHAPE))
                    support.add(b);
            }
        }finally{WorldBridge.quietGround(false);}
    }
    private static void retaliate(Mob mob,ProxyEntity attacker){
        if(mob.isNoAi() || !mob.isAlive() || MobWar.stormKin(mob) ||
           !(mob instanceof net.minecraft.world.entity.monster.Enemy || mob instanceof NeutralMob) ||
           attacker.isRemoved() || attacker.eaten() || !mob.canAttack(attacker))return;
        mob.setLastHurtByMob(attacker);
        mob.setTarget(attacker);
        var brain=mob.getBrain();
        if(brain.checkMemory(MemoryModuleType.ATTACK_TARGET,MemoryStatus.REGISTERED)){
            brain.eraseMemory(MemoryModuleType.CANT_REACH_WALK_TARGET_SINCE);
            brain.setMemoryWithExpiry(MemoryModuleType.ATTACK_TARGET,attacker,160L);
        }
    }
    static void tick(ServerLevel level, Map<Integer,ProxyEntity> proxies){
        if(!Passthrough.active){queue.clear();stats.clear();wet=0;clearSupport(level);return;}
        supportFeet(level);
        // Brain-based mobs (e.g. piglin brutes) do not consult targetSelector.
        // Seed their target memory only when idle. Leave movement and attack
        // cooldowns to Minecraft, and don't turn passive animals hostile.
        if(!proxies.isEmpty() && level.getGameTime()%10==0){
            int budget=64;
            for(var entity:level.getAllEntities()){
                if(!(entity instanceof Mob mob) || !(mob instanceof net.minecraft.world.entity.monster.Enemy)
                   || MobWar.stormKin(mob) || mob.isNoAi() || mob.getTarget()!=null)continue;
                if(--budget<0)break;
                var memory=net.minecraft.world.entity.ai.memory.MemoryModuleType.ATTACK_TARGET;
                boolean brain=mob.getBrain().checkMemory(memory,MemoryStatus.REGISTERED);
                if(brain && mob.getBrain().hasMemoryValue(memory))continue;
                double nearest=32*32;
                ProxyEntity best=null;
                for(var a:proxies.values()){
                    double d=mob.distanceToSqr(a);
                    if(!a.isRemoved() && !a.eaten() && d<nearest && mob.canAttack(a)){best=a;nearest=d;}
                }
                if(best!=null){
                    mob.setTarget(best);
                    if(brain)mob.getBrain().setMemoryWithExpiry(memory,best,40L);
                }
            }
        }
        if(stats.size()>256)stats.keySet().retainAll(proxies.keySet());
        proxies.forEach((h,p)->{
            Stats s=stats.get(h);
            if(s!=null && s.hp()>0 && Float.isFinite(s.hp())){
                var max=p.getAttribute(Attributes.MAX_HEALTH);
                if(max!=null && max.getBaseValue()<s.hp())max.setBaseValue(Math.min(1024,s.hp()));
                p.setHealth(s.hp());
            }
        });
        for(int i=0;i<64;i++){
            JsonObject m=queue.poll();
            if(m==null)break;
            try{
                float d=m.get("d").getAsFloat();
                if(!(d>0 && d<=1000))continue;
                if(m.get("t").getAsString().equals("jakhurt")){
                    for(var p:level.players())if(p.getUUID().equals(SteveMotion.owner) && SteveMotion.enabled && !p.isCreative() && !p.isSpectator())
                        p.hurt(level.damageSources().generic(),d);
                    continue;
                }
                ProxyEntity p=proxies.get(m.get("h").getAsInt());
                if(p==null || p.held() || p.eaten() || p.isRemoved())continue;
                if(!(level.getEntity(m.get("id").getAsInt()) instanceof Mob target) || !target.isAlive())continue;
                if(m.get("t").getAsString().equals("jakmelee")){
                    if(target.distanceToSqr(p)<25 && target.hurt(level.damageSources().mobAttack(p),d))
                        retaliate(target,p);
                    continue;
                }
                double speed=m.get("speed").getAsDouble();
                if(!(speed>0 && speed<=64))continue;
                var xyz=m.getAsJsonArray("pos");
                Vec3 start=new Vec3(xyz.get(0).getAsDouble(),xyz.get(1).getAsDouble(),xyz.get(2).getAsDouble());
                if(!(start.distanceToSqr(p.position())<256))continue;
                Bolt shot=bolt.get().create(level);
                if(shot==null)continue;
                shot.setOwner(p);shot.setPos(start);shot.mark=target;shot.speed=speed;shot.damage=d;
                shot.setNoGravity(true);shot.pickup=net.minecraft.world.entity.projectile.AbstractArrow.Pickup.DISALLOWED;
                shot.aim(); level.addFreshEntity(shot);
            }catch(RuntimeException ignored){/* malformed local message */}
        }
    }
    public static final class Bolt extends Arrow {
        Mob mark;
        double speed;
        float damage;
        Bolt(EntityType<? extends Bolt> t,Level l){super(t,l);}
        void aim(){setDeltaMovement(mark.getBoundingBox().getCenter().subtract(position()).normalize().scale(speed));}
        @Override public void tick(){
            if(!level().isClientSide){
                if(mark==null || !mark.isAlive() || tickCount>400 || inGround || !Passthrough.active){discard();return;}
                aim();
            }
            super.tick();
        }
        @Override protected boolean canHitEntity(Entity e){return e==mark && super.canHitEntity(e);}
        @Override protected void onHitEntity(net.minecraft.world.phys.EntityHitResult hit){
            if(!level().isClientSide && hit.getEntity()==mark)
                if(getOwner() instanceof ProxyEntity shooter && mark.hurt(damageSources().arrow(this,shooter),damage))
                    retaliate(mark,shooter);
            discard();
        }
    }
}