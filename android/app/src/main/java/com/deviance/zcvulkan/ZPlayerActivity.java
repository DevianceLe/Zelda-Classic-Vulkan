package com.deviance.zcvulkan;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/**
 * zplayer's activity. SDL3 is linked statically into libzplayer.so, which
 * also holds the game and exports SDL_main (src/port/entry/zplayer_main.cpp).
 *
 * Quests come in through Android's file picker (the file window's "Add
 * quests" button calls pickQuests()), or from another app: "Open with" and
 * "Share". QuestImport copies them; src/port/entry/android_quests.cpp gets
 * their paths.
 */
public class ZPlayerActivity extends SDLActivity {
    private static final String TAG = "ZC";
    private static final int REQUEST_QUESTS = 0x5A43;   // SDL counts its own up from 0

    /** The quest just added, relative to the game folder. */
    private static native void nativeQuestAdded(String path);

    @Override
    protected String[] getLibraries() {
        return new String[] { "zplayer" };
    }

    /**
     * The player's command line, from the launch intent's "args" extra, e.g.
     *   adb shell am start -n com.deviance.zcvulkan/.ZPlayerActivity --es args "-replay walk.zcr -framehash fh.txt"
     * Paths are relative to the game folder (internal storage, files/game).
     */
    @Override
    protected String[] getArguments() {
        String args = getIntent() != null ? getIntent().getStringExtra("args") : null;
        if (args == null || args.trim().isEmpty())
            return new String[0];
        return args.trim().split("\\s+");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mBrokenLibraries)
            return;     // SDL shows what is wrong
        // No frame around the whole picture once a key or a gamepad's button is pressed.
        if (mSurface != null)
            mSurface.setDefaultFocusHighlightEnabled(false);
        // Not again when Android brings the app back with the intent it was once started with.
        Intent intent = getIntent();
        if (savedInstanceState == null && intent != null
                && (intent.getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) == 0)
            takeFiles(intent);
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if (!mBrokenLibraries)
            takeFiles(intent);
    }

    /** "Open with" and "Share" of another app. */
    private void takeFiles(Intent intent) {
        List<Uri> uris = new ArrayList<>();
        String action = intent.getAction();
        if (Intent.ACTION_VIEW.equals(action)) {
            if (intent.getData() != null)
                uris.add(intent.getData());
        } else if (Intent.ACTION_SEND.equals(action)) {
            Uri uri = intent.getParcelableExtra(Intent.EXTRA_STREAM);
            if (uri != null)
                uris.add(uri);
        } else if (Intent.ACTION_SEND_MULTIPLE.equals(action)) {
            List<Uri> many = intent.getParcelableArrayListExtra(Intent.EXTRA_STREAM);
            if (many != null)
                uris.addAll(many);
        }
        uris.removeAll(Collections.singleton(null));
        if (!uris.isEmpty())
            importFiles(uris, false);
    }

    /** Called by the player (android_quests.cpp), on its own thread: shows Android's file picker. */
    public static boolean pickQuests() {
        final Activity activity = mSingleton;
        if (activity == null)
            return false;
        activity.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                // Quests have no type of their own that Android knows, so every file is offered.
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("*/*");
                intent.putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true);
                // Start where browsers put their downloads (a hint; pickers that don't know it ignore it).
                intent.putExtra(DocumentsContract.EXTRA_INITIAL_URI, DocumentsContract.buildDocumentUri(
                        "com.android.externalstorage.documents", "primary:Download"));
                try {
                    activity.startActivityForResult(intent, REQUEST_QUESTS);
                } catch (ActivityNotFoundException e) {
                    Log.w(TAG, "no file picker", e);
                    show(activity, "No file picker", "This device has no app to pick files with. "
                            + "Open the quest from the app it was downloaded with, or share it with ZC.");
                }
            }
        });
        return true;
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != REQUEST_QUESTS) {
            super.onActivityResult(requestCode, resultCode, data);
            return;
        }
        if (resultCode != RESULT_OK || data == null)
            return;
        List<Uri> uris = new ArrayList<>();
        ClipData many = data.getClipData();
        if (many != null) {
            for (int i = 0; i < many.getItemCount(); ++i)
                if (many.getItemAt(i).getUri() != null)
                    uris.add(many.getItemAt(i).getUri());
        } else if (data.getData() != null) {
            uris.add(data.getData());
        }
        if (!uris.isEmpty())
            importFiles(uris, true);
    }

    private void importFiles(final List<Uri> uris, final boolean picked) {
        final QuestImport files = new QuestImport(this);
        new Thread(new Runnable() {
            @Override
            public void run() {
                files.read(uris);
                runOnUiThread(new Runnable() {
                    @Override
                    public void run() {
                        askAndFinish(files, picked);
                    }
                });
            }
        }, "ZC import").start();
    }

    private void askAndFinish(final QuestImport files, final boolean picked) {
        if (files.changed.isEmpty() || isFinishing()) {
            finishImport(files, picked, false);
            return;
        }
        StringBuilder text = new StringBuilder();
        for (String path : files.changed)
            text.append(QuestImport.quoted(path)).append('\n');
        text.append(files.changed.size() == 1
                ? "\nYou already have another version of this file. Use the new one instead? Your saved games stay."
                : "\nYou already have other versions of these files. Use the new ones instead? Your saved games stay.");
        new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle("Replace?")
                .setMessage(text)
                .setCancelable(false)
                .setPositiveButton("Replace", (dialog, which) -> finishImport(files, picked, true))
                .setNegativeButton("Keep the old", (dialog, which) -> finishImport(files, picked, false))
                .show();
    }

    private void finishImport(QuestImport files, boolean picked, boolean replace) {
        files.commit(replace);
        if (!files.quests.isEmpty())
            nativeQuestAdded(QuestImport.FOLDER + "/" + files.quests.get(0));
        if (isFinishing())
            return;

        StringBuilder text = new StringBuilder();
        // The file window shows a quest picked there by itself; from elsewhere it takes a word on what to do next.
        if (!files.quests.isEmpty() && !picked) {
            text.append(files.quests.size() == 1 ? files.quests.get(0) : files.quests.size() + " quests")
                .append(files.quests.size() == 1 ? " is ready to play.\n\n" : " are ready to play.\n\n")
                .append("On the screen with the save files, register a name, press A on it, then A again for CUSTOM QUEST.");
        } else if (files.quests.isEmpty() && files.music > 0) {
            text.append(files.music == 1 ? "1 music file was added." : files.music + " music files were added.")
                .append(" Quests in the same folder can play it.");
        }
        for (String problem : files.problems)
            text.append(text.length() > 0 ? "\n\n" : "").append(problem);
        if (text.length() == 0)
            return;
        String title = !files.quests.isEmpty() ? (files.quests.size() == 1 ? "Quest added" : "Quests added")
                : files.music > 0 ? "Music added" : "Nothing was added";
        show(this, title, text.toString());
    }

    private static void show(Activity activity, String title, String text) {
        new AlertDialog.Builder(activity, android.R.style.Theme_DeviceDefault_Dialog_Alert)
                .setTitle(title).setMessage(text).setPositiveButton(android.R.string.ok, null).show();
    }
}
