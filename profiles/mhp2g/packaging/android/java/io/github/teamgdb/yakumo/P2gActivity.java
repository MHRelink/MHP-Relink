package io.github.teamgdb.yakumo;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.FileAlreadyExistsException;
import java.nio.file.Files;
import java.nio.file.Path;

public final class P2gActivity extends YakumoActivity {
    @Override protected String[] getLibraries() {
        return new String[]{"SDL3", "p2g"};
    }

    @Override protected boolean isP2g() { return true; }

    interface AssetSource { InputStream open(String name) throws IOException; }

    static void seedDefaults(Path root, AssetSource assets) throws IOException {
        Path cheats = root.resolve("cheats/ULJM05500.ini");
        if (!Files.exists(cheats)) {
            Files.createDirectories(cheats.getParent());
            Path tmp = Files.createTempFile(cheats.getParent(), "cheats-", ".seed");
            try (InputStream in = assets.open("p2g-default/cheats/ULJM05500.ini")) {
                Files.copy(in, tmp, java.nio.file.StandardCopyOption.REPLACE_EXISTING);
                Files.move(tmp, cheats);
            } catch (FileAlreadyExistsException ignored) {
                // A concurrent start installed it first.
            } finally {
                Files.deleteIfExists(tmp);
            }
        }
        // Quests and characters share a signed save. Never fill gaps in an existing save.
        String folder = "ms0/PSP/SAVEDATA/ULJM05500";
        Path save = root.resolve(folder);
        if (Files.exists(save)) return;
        Files.createDirectories(save.getParent());
        Path staging = Files.createTempDirectory(save.getParent(), ".quests-");
        String[] names = {"ICON0.PNG", "MHP2NDG.BIN", "PARAM.SFO", "PIC1.PNG"};
        try {
            for (String name : names) {
                try (InputStream in = assets.open("p2g-default/" + folder + "/" + name)) {
                    Files.copy(in, staging.resolve(name));
                }
            }
            Files.move(staging, save);
        } catch (FileAlreadyExistsException ignored) {
            // Keep the complete directory already in place.
        } finally {
            for (String name : names) Files.deleteIfExists(staging.resolve(name));
            Files.deleteIfExists(staging);
        }
    }

    void seedDefaultsIfBundled() throws IOException {
        String[] files = getAssets().list("p2g-default");
        if (files != null && files.length > 0) seedDefaults(getFilesDir().toPath(), getAssets()::open);
    }

    @Override public void loadLibraries() {
        try {
            seedDefaultsIfBundled();
        } catch (IOException e) {
            throw new IllegalStateException("无法安装 P2G 预置数据", e);
        }
        super.loadLibraries();
    }

    // SDL caches getFilesDir() for the lifetime of this game process, including logs and saves.
    @Override public File getFilesDir() {
        File dir = new File(super.getFilesDir(), "p2g");
        if (!dir.isDirectory() && !dir.mkdirs() && !dir.isDirectory()) {
            throw new IllegalStateException("无法创建 P2G 数据目录");
        }
        return dir;
    }
}
