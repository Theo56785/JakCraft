package dev.rehan.passthrough.client;
import com.google.gson.JsonParser;
import dev.rehan.passthrough.SteveMotion;
import java.util.UUID;

// Exercises the packaged client protocol without launching Minecraft.
public final class SteveTest {
    public static void main(String[] args) throws Exception {
        var id = UUID.randomUUID();
        SteveMotion.owner = id;
        if (SteveMotion.boost(id)) throw new AssertionError("F7 off");
        SteveMotion.enabled = true;
        if (!SteveMotion.boost(id) || SteveMotion.boost(UUID.randomUUID()) ||
            SteveMotion.SPEED != 1.35 || SteveMotion.multiplier("NaN") != 1.35 ||
            SteveMotion.multiplier("1") != 1.0) throw new AssertionError("speed");
        SteveMotion.enabled = false;
        if (SteveMotion.boost(id)) throw new AssertionError("release");
        HostState.update(JsonParser.parseString("""
            {"t":"cam","f":23,"p":[0,65.62,0],"pl":[0,64,0],"r":[12,-5,0],
             "walk":true,"session":7,"move":81,"fp":true}
            """).getAsJsonObject());
        var p=HostState.live();
        if(p==null || !p.drive() || !p.firstPerson() || HostState.movement!=81 ||
           HostState.session!=7 || p.lookYaw()!=12 || p.lookPitch()!=-5) throw new AssertionError();
        Thread.sleep(340);
        if(HostState.live()==null || HostState.freshKeys()) throw new AssertionError("pose vs stale keys");
        HostState.update(JsonParser.parseString("""
            {"t":"cam","p":[0,64,0],"r":[0,0,0],"fp":false}
            """).getAsJsonObject());
        if(HostState.live().drive() || HostState.live().firstPerson() || HostState.movement!=0)
            throw new AssertionError("reset");
        System.out.println("PASS speed scope, Steve walking, first person, keys, timeout and reset");
    }
}
