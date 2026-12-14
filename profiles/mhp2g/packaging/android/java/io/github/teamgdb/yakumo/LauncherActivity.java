package io.github.teamgdb.yakumo;

import android.app.Activity;
import android.content.Intent;
import android.graphics.BitmapFactory;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.IBinder;
import android.os.RemoteException;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;

public final class LauncherActivity extends Activity {
    static final int P3 = 3, P2G = 2;
    private static final int WRAP = -2, FILL = -1;
    private final TextView[] actions = new TextView[2];
    private boolean starting;
    private IBinder exitingGame;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
            View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setBackgroundColor(0xff141618);
        page.setPadding(dp(32), dp(15), dp(32), dp(22));
        LinearLayout header = new LinearLayout(this);
        header.setGravity(Gravity.CENTER_VERTICAL);
        ImageView icon = new ImageView(this);
        icon.setImageDrawable(getApplicationInfo().loadIcon(getPackageManager()));
        header.addView(icon, dp(34), dp(34));
        TextView title = label("MHP Relink", 20, 0xfff8edd4, true);
        title.setPadding(dp(10), 0, 0, 0);
        header.addView(title, new LinearLayout.LayoutParams(0, WRAP, 1));
        header.addView(label("选择游戏", 15, 0xffd4c7ae, false));
        page.addView(header, FILL, WRAP);
        LinearLayout games = new LinearLayout(this);
        games.setPadding(0, dp(15), 0, 0);
        page.addView(games, new LinearLayout.LayoutParams(FILL, 0, 1));
        games.addView(card(P3, "P3", "携带版 3rd HD", "NPJB-40001", 0xffffd68b),
            new LinearLayout.LayoutParams(0, FILL, 1));
        games.addView(new View(this), dp(16), FILL);
        games.addView(card(P2G, "P2G", "携带版 2nd G", "ULJM-05500  ·  汉化 v5", 0xffb9e9f8),
            new LinearLayout.LayoutParams(0, FILL, 1));
        setContentView(page);
    }

    private int dp(int n) { return Math.round(n * getResources().getDisplayMetrics().density); }

    private TextView label(String text, int sp, int color, boolean bold) {
        TextView v = new TextView(this);
        v.setText(text);
        v.setTextColor(color);
        v.setTextSize(sp);
        v.setSingleLine();
        v.setAutoSizeTextTypeUniformWithConfiguration(10, sp, 1, android.util.TypedValue.COMPLEX_UNIT_SP);
        if (bold) v.setTypeface(Typeface.DEFAULT_BOLD);
        return v;
    }

    private FrameLayout card(int game, String name, String version, String disc, int accent) {
        FrameLayout card = new FrameLayout(this);
        card.setTag(name);
        card.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
        card.setFocusable(true);
        card.setOnClickListener(v -> launch(game));
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(0xff292d35);
        shape.setCornerRadius(dp(14));
        card.setBackground(shape);
        card.setClipToOutline(true);
        ImageView art = new ImageView(this);
        art.setScaleType(ImageView.ScaleType.CENTER_CROP);
        try (InputStream image = getAssets().open("launcher/" + name + ".png")) {
            art.setImageBitmap(BitmapFactory.decodeStream(image));
        } catch (IOException ignored) { /* The solid background keeps both titles readable. */ }
        card.addView(art, FILL, FILL);
        LinearLayout text = new LinearLayout(this);
        text.setOrientation(LinearLayout.VERTICAL);
        text.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        text.setGravity(Gravity.BOTTOM);
        text.setPadding(dp(20), dp(10), dp(20), dp(16));
        text.addView(label(name, 38, 0xffffffff, true), FILL, dp(48));
        text.addView(label("怪物猎人 " + version, 17, 0xfffffaf0, true), FILL, dp(26));
        text.addView(label(disc, 12, 0xffdededf, false), FILL, dp(21));
        TextView action = label("", 15, accent, true);
        action.setGravity(Gravity.BOTTOM | Gravity.END);
        action.setTag(name + "，怪物猎人 " + version + "，" + disc);
        text.addView(action, FILL, dp(34));
        actions[game == P3 ? 0 : 1] = action;
        card.addView(text, FILL, FILL);
        android.graphics.drawable.StateListDrawable states = new android.graphics.drawable.StateListDrawable();
        shape = new GradientDrawable();
        shape.setCornerRadius(dp(14));
        shape.setStroke(dp(3), accent);
        states.addState(new int[]{android.R.attr.state_pressed}, new android.graphics.drawable.ColorDrawable(0x40ffffff));
        states.addState(new int[]{android.R.attr.state_focused}, shape);
        card.setForeground(states);
        return card;
    }

    @Override protected void onResume() {
        super.onResume();
        File root = getFilesDir();
        update(actions[0], root);
        update(actions[1], new File(root, "p2g"));
    }

    private void update(TextView action, File folder) {
        boolean ready = new File(folder, "EBOOT.ELF").isFile() && new File(folder, "disc.iso").isFile();
        String label = ready ? "开始游戏" : "导入镜像";
        action.setText(label + "  ›");
        ((View) action.getParent().getParent()).setContentDescription(action.getTag() + "，" + label);
    }

    private void launch(int game) {
        if (starting || exitingGame != null || isFinishing() || isDestroyed()) return;
        starting = true;
        startActivityForResult(new Intent(this, game == P3 ? YakumoActivity.class : P2gActivity.class), game);
    }

    @Override protected void onActivityResult(int game, int result, Intent data) {
        super.onActivityResult(game, result, data);
        if (game != P3 && game != P2G) return;
        starting = false;
        if (result != RESULT_OK || data == null || data.getExtras() == null) return;
        exitingGame = data.getExtras().getBinder(YakumoActivity.GAME_PROCESS);
        if (exitingGame == null) return;
        // The activity result may arrive before SDL has torn down the old process.
        try {
            exitingGame.linkToDeath(() -> runOnUiThread(() -> {
                exitingGame = null;
                launch(game);
            }), 0);
        } catch (RemoteException alreadyStopped) {
            exitingGame = null;
            launch(game);
        }
    }
}
