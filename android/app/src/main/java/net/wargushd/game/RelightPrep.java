package net.wargushd.game;

/**
 * WargusHD 4.x: JNI bridge to librelight.so for generating .wrl layer packs
 * from the player's local Warcraft II: Remastered assets.
 */
public final class RelightPrep {
    private static boolean sLoaded = false;

    static {
        try {
            System.loadLibrary("relight");
            sLoaded = true;
        } catch (UnsatisfiedLinkError ignored) {
            sLoaded = false;
        }
    }

    private RelightPrep() {}

    public static boolean isAvailable() {
        return sLoaded;
    }

    public static native int nativeCoreVersion();

    public static native int nativePrepAtlas(String atlasPath, String recipesDir, String outDir);
}
