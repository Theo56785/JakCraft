package dev.rehan.passthrough;

import java.util.UUID;

// Shared by the local client and its integrated server. No Minecraft client
// types here: the Player mixin also runs on the server thread.
public final class SteveMotion {
    public static volatile int keys;
    public static volatile boolean enabled;
    public static volatile UUID owner;
    public static final UUID SPEED_ID = UUID.fromString("b91145c1-1b78-44f4-a6b5-14ac81c05adc");
    public static final double SPEED = multiplier(System.getProperty("jakcraft.speed", "1.35"));

    public static double multiplier(String option) {
        try {
            double value = Double.parseDouble(option);
            if (Double.isFinite(value)) return Math.max(1.0, Math.min(value, 2.0));
        } catch (NumberFormatException ignored) {}
        return 1.35;
    }

    public static boolean boost(UUID id) {
        return enabled && SPEED > 1.0 && id != null && id.equals(owner);
    }
}