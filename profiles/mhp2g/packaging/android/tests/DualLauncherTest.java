package io.github.teamgdb.yakumo;

import android.app.Activity;
import android.content.Intent;
import android.os.Binder;
import android.os.Bundle;
import android.view.View;
import org.junit.After;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.libsdl.app.SDL;
import org.libsdl.app.SDLActivity;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.Shadows;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.ConscryptMode;
import org.robolectric.util.ReflectionHelpers;
import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.File;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk = {29, 35}, manifest = Config.NONE, qualifiers = "w732dp-h360dp-land")
@ConscryptMode(ConscryptMode.Mode.OFF)
public class DualLauncherTest {
    @After public void reset() {
        ReflectionHelpers.setStaticField(SDLActivity.class, "mSingleton", null);
        ReflectionHelpers.setStaticField(SDL.class, "mContext", null);
    }

    @Test public void oneGameAtATimeAndQuitReturnsToSelection() {
        var activity = Robolectric.buildActivity(LauncherActivity.class).setup().get();
        View root = activity.getWindow().getDecorView();
        View p3 = root.findViewWithTag("P3"), p2g = root.findViewWithTag("P2G");
        assertTrue(p3.isFocusable() && p2g.isFocusable());
        assertTrue(p3.performClick());
        assertTrue(p2g.performClick());
        var shadow = Shadows.shadowOf(activity);
        assertEquals(YakumoActivity.class.getName(), shadow.getNextStartedActivity().getComponent().getClassName());
        assertNull(shadow.getNextStartedActivity());
        activity.onActivityResult(LauncherActivity.P3, Activity.RESULT_CANCELED, null);
        assertNull(shadow.getNextStartedActivity());
        assertTrue(p2g.performClick());
        assertEquals(P2gActivity.class.getName(), shadow.getNextStartedActivity().getComponent().getClassName());
    }

    @Test public void eachCardReflectsOnlyItsOwnInstallation() throws Exception {
        var controller = Robolectric.buildActivity(LauncherActivity.class).create().start();
        var launcher = controller.get();
        Path root = launcher.getFilesDir().toPath();
        Files.createFile(root.resolve("disc.iso"));
        Files.createFile(root.resolve("EBOOT.ELF"));
        controller.resume();
        View decor = launcher.getWindow().getDecorView();
        assertTrue(decor.findViewWithTag("P3").getContentDescription().toString().endsWith("开始游戏"));
        assertTrue(decor.findViewWithTag("P2G").getContentDescription().toString().endsWith("导入镜像"));
    }

    @Test public void sdlResolvesTheCorrectGameLibraryAndPrivateDirectory() throws Exception {
        var p3 = Robolectric.buildActivity(YakumoActivity.class).get();
        var p2g = Robolectric.buildActivity(P2gActivity.class).get();
        assertEquals(p3.getApplicationContext().getFilesDir(), p3.getFilesDir());
        assertEquals(new File(p3.getFilesDir(), "p2g"), p2g.getFilesDir());
        for (var game : new YakumoActivity[]{p3, p2g}) {
            ReflectionHelpers.setStaticField(SDLActivity.class, "mSingleton", game);
            ReflectionHelpers.setStaticField(SDL.class, "mContext", game);
            assertEquals(game.getFilesDir(), SDLActivity.getContext().getFilesDir());
            String sharedObject = ReflectionHelpers.callInstanceMethod(game, "getMainSharedObject");
            assertTrue(sharedObject.endsWith(game == p3 ? "/libmain.so" : "/libp2g.so"));
            assertNotNull(game.getClass().getMethod("pickDocument"));
            assertNotNull(game.getClass().getMethod("unpackSaveZip", String.class, String.class));
        }
    }

    @Test public void restartOnlyReopensTheRequestingGameAfterItsProcessExits() {
        var launcher = Robolectric.buildActivity(LauncherActivity.class).setup().get();
        var game = Robolectric.buildActivity(P2gActivity.class).get();
        ReflectionHelpers.setStaticField(SDLActivity.class, "mSingleton", game);
        YakumoActivity.relaunch();
        assertEquals(Activity.RESULT_OK, Shadows.shadowOf(game).getResultCode());
        Intent result = Shadows.shadowOf(game).getResultIntent();
        assertNotNull(result.getExtras().getBinder("gameProcess"));
        class GameProcess extends Binder {
            DeathRecipient callback;
            @Override public void linkToDeath(DeathRecipient recipient, int flags) { callback = recipient; }
        }
        GameProcess process = new GameProcess();
        Bundle data = new Bundle();
        data.putBinder("gameProcess", process);
        launcher.onActivityResult(LauncherActivity.P2G, Activity.RESULT_OK, result.putExtras(data));
        assertNull(Shadows.shadowOf(launcher).getNextStartedActivity());
        process.callback.binderDied();
        assertEquals(P2gActivity.class.getName(), Shadows.shadowOf(launcher).getNextStartedActivity().getComponent().getClassName());
    }

    @Test public void archiveOnlyImportsTheSelectedGame() throws Exception {
        var activity = Robolectric.buildActivity(P2gActivity.class).get();
        Path parent = activity.getCacheDir().toPath();
        Path zipPath = Files.createTempFile(parent, "save", ".zip");
        try (var zip = new ZipOutputStream(Files.newOutputStream(zipPath))) {
            for (String path : new String[]{"ULJM05500/PARAM.SFO", "ULJM05500/MHP2NDG.BIN", "ULJM05500/MHP3RD.BIN",
                    "ULJM05800/PARAM.SFO", "ULJM05800/MHP3RD.BIN"}) {
                zip.putNextEntry(new ZipEntry("PSP/SAVEDATA/" + path));
                zip.write(1);
                zip.closeEntry();
            }
        }
        for (var game : new YakumoActivity[]{activity, Robolectric.buildActivity(YakumoActivity.class).get()}) {
            ReflectionHelpers.setStaticField(SDLActivity.class, "mSingleton", game);
            Path stage = Files.createTempDirectory(parent, "staging");
            assertTrue(YakumoActivity.unpackSaveZip(zipPath.toString(), stage.toString()));
            assertEquals(game == activity, Files.exists(stage.resolve("ULJM05500/MHP2NDG.BIN")));
            assertEquals(game != activity, Files.exists(stage.resolve("ULJM05800/MHP3RD.BIN")));
            assertFalse(Files.exists(stage.resolve("ULJM05500/MHP3RD.BIN")));
        }
    }
    @Test public void questArchiveMapsOneSourceOnly() throws Exception {
        var game = Robolectric.buildActivity(P2gActivity.class).get();
        Path parent = game.getCacheDir().toPath();
        for (String folder : new String[]{"P2G配信任务/", "ULJM05500/", "other/P2G配信任务/"}) {
            Path archive = Files.createTempFile(parent, "quests", ".zip");
            try (var zip = new ZipOutputStream(Files.newOutputStream(archive))) {
                for (String name : new String[]{"P2G配信任务/PARAM.SFO", folder + "MHP2NDG.BIN"}) {
                    zip.putNextEntry(new ZipEntry(name));
                    zip.write(1);
                }
            }
            ReflectionHelpers.setStaticField(SDLActivity.class, "mSingleton", game);
            Path stage = Files.createTempDirectory(parent, "stage");
            boolean valid = folder.equals("P2G配信任务/");
            assertEquals(valid, YakumoActivity.unpackSaveZip(archive.toString(), stage.toString()));
            assertEquals(valid, Files.exists(stage.resolve("ULJM05500/MHP2NDG.BIN")));
            assertFalse(Files.exists(stage.resolve("P2G配信任务")));
            ReflectionHelpers.setStaticField(SDLActivity.class, "mSingleton", null);
            assertFalse(YakumoActivity.unpackSaveZip(archive.toString(), Files.createTempDirectory(parent, "p3").toString()));
        }
    }

    @Test public void noBundledDefaultsLeavesThePlayerDirectoryEmpty() throws Exception {
        for (var game : new YakumoActivity[]{Robolectric.buildActivity(YakumoActivity.class).get(),
                Robolectric.buildActivity(P2gActivity.class).get()}) {
            game.seedDefaultsIfBundled();
            Path root = game.getFilesDir().toPath();
            assertFalse(Files.exists(root.resolve("cheats")));
            assertFalse(Files.exists(root.resolve("ms0")));
        }
    }

    @Test public void p3SeedsOnlyMissingQuestsAlongsideExistingCharacters() throws Exception {
        var game = Robolectric.buildActivity(YakumoActivity.class).get();
        Path root = game.getFilesDir().toPath();
        Path saves = root.resolve("ms0/PSP/SAVEDATA");
        Path character = Files.createDirectories(saves.resolve("ULJM05800")).resolve("MHP3RD.BIN");
        Files.write(character, new byte[]{7});
        Path quests = saves.resolve("ULJM05800QST");
        game.seedDefaults(root, name -> {
            assertTrue(name.startsWith("ms0/PSP/SAVEDATA/ULJM05800QST/"));
            return new ByteArrayInputStream(new byte[]{1});
        });
        for (String file : new String[]{"ICON0.PNG", "MHP3RD.BIN", "PARAM.SFO", "PIC1.PNG"})
            assertArrayEquals(new byte[]{1}, Files.readAllBytes(quests.resolve(file)));
        assertArrayEquals(new byte[]{7}, Files.readAllBytes(character));
        Files.delete(quests.resolve("PARAM.SFO"));
        game.seedDefaults(root, name -> { throw new AssertionError(name); });
        assertFalse(Files.exists(quests.resolve("PARAM.SFO")));
    }

    @Test public void seedInstallsWholeSaveOnceAndPreservesPlayerFiles() throws Exception {
        var game = Robolectric.buildActivity(P2gActivity.class).get();
        Path root = game.getFilesDir().toPath();
        Path save = root.resolve("ms0/PSP/SAVEDATA/ULJM05500");
        Path ini = root.resolve("cheats/ULJM05500.ini");
        P2gActivity.AssetSource sample = name -> new ByteArrayInputStream(new byte[]{1});
        assertThrows(IOException.class, () -> game.seedDefaults(root, name -> {
            if (name.endsWith("PARAM.SFO")) throw new IOException("interrupted");
            return sample.open(name);
        }));
        assertFalse(Files.exists(save));
        game.seedDefaults(root, sample);
        assertTrue(Files.isRegularFile(save.resolve("PARAM.SFO")));
        assertTrue(Files.isRegularFile(save.resolve("MHP2NDG.BIN")));
        Files.write(ini, new byte[]{2});
        Files.write(save.resolve("MHP2NDG.BIN"), new byte[]{3});
        Files.delete(save.resolve("PARAM.SFO"));
        game.seedDefaults(root, sample);
        assertArrayEquals(new byte[]{2}, Files.readAllBytes(ini));
        assertArrayEquals(new byte[]{3}, Files.readAllBytes(save.resolve("MHP2NDG.BIN")));
        assertFalse(Files.exists(save.resolve("PARAM.SFO")));
    }
}
