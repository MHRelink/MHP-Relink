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

    @Override void seedDefaults(Path root, AssetSource assets) throws IOException {
        Path cheats = root.resolve("cheats/ULJM05500.ini");
        if (!Files.exists(cheats)) {
            Files.createDirectories(cheats.getParent());
            Path tmp = Files.createTempFile(cheats.getParent(), "cheats-", ".seed");
            try (InputStream in = assets.open("cheats/ULJM05500.ini")) {
                Files.copy(in, tmp, java.nio.file.StandardCopyOption.REPLACE_EXISTING);
                Files.move(tmp, cheats);
            } catch (FileAlreadyExistsException ignored) {
                // A concurrent start installed it first.
            } finally {
                Files.deleteIfExists(tmp);
            }
        }
        seedSave(root, assets, "ULJM05500", "MHP2NDG.BIN");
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
