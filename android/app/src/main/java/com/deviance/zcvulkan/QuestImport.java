package com.deviance.zcvulkan;

import android.content.ContentResolver;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.util.Log;

import java.io.BufferedInputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.zip.ZipEntry;
import java.util.zip.ZipException;
import java.util.zip.ZipInputStream;

/**
 * Copies quests, and the music that comes with them, into the player's own
 * folder "quests" (inside its game folder), where the player can read them
 * like any file. The files come as content links from Android's file picker or
 * from another app, so no storage permission is needed.
 *
 * A .zip is unpacked: a single file goes straight into "quests", several get a
 * folder named after the zip, laid out as in the zip (a quest looks for its
 * music beside itself or in a folder "Music" there).
 *
 * read() copies everything into a temporary folder (any thread); commit() then
 * moves it into place, so a copy that fails half way leaves nothing behind.
 */
final class QuestImport {
    static final String FOLDER = "quests";

    private static final String TAG = "ZC";
    private static final Set<String> MUSIC = new HashSet<>(Arrays.asList(
            "nsf", "ogg", "mp3", "it", "xm", "s3m", "mod", "spc", "gbs", "vgm", "gym"));
    private static final long KEEP_FREE = 50L * 1024 * 1024;   // never fill the device up
    private static final int MAX_NAME = 120;                   // characters of one name

    /** Files that couldn't be added, each with its reason, for the user. */
    final List<String> problems = new ArrayList<>();
    /** Quests (relative to "quests") that are there already with other contents. */
    final List<String> changed = new ArrayList<>();
    /** What commit() put in place, relative to "quests". */
    final List<String> quests = new ArrayList<>();
    int music = 0;

    private static boolean cleaned = false;

    private final ContentResolver resolver;
    private final File target;
    private final File staging;

    QuestImport(Context context) {
        resolver = context.getContentResolver();
        target = new File(new File(context.getFilesDir(), "game"), FOLDER);
        File cache = context.getCacheDir();
        synchronized (QuestImport.class) {
            File[] old = cleaned ? null : cache.listFiles();
            cleaned = true;
            if (old != null)
                for (File f : old)      // of an import that Android ended half way
                    if (f.getName().startsWith("import-"))
                        delete(f);
        }
        staging = new File(cache, "import-" + System.nanoTime());
    }

    // ---- reading ----

    void read(List<Uri> uris) {
        for (Uri uri : uris) {
            String name = "?";
            try {
                name = displayName(uri);
                readOne(uri, name);
            } catch (Refused e) {
                problems.add(quoted(name) + ": " + e.getMessage());
            } catch (Exception e) {     // the other app's provider may throw anything
                Log.w(TAG, "import of " + uri + " failed", e);
                problems.add(quoted(name) + ": it couldn't be read.");
            }
        }
        for (String path : filesIn(staging)) {
            File old = new File(target, path);
            if (old.isFile() && !sameContents(old, new File(staging, path)))
                changed.add(path);
        }
    }

    private void readOne(Uri uri, String name) throws IOException {
        // Only links that another app hands out: a file:// path could name the player's own files.
        if (!ContentResolver.SCHEME_CONTENT.equals(uri.getScheme()))
            throw new Refused("it couldn't be read.");
        String clean = cleanName(name);
        if ("zip".equals(extension(clean))) {
            readZip(uri, clean.substring(0, clean.length() - 4));
            return;
        }
        if (!wanted(clean))
            throw new Refused("this isn't a quest (.qst), a .zip or a music file.");
        try (InputStream in = open(uri)) {
            copy(in, new File(staging, clean));
        }
    }

    private void readZip(Uri uri, String base) throws IOException {
        File unpacked = new File(staging, ".zip");
        delete(unpacked);
        try {
            try {
                unzip(uri, unpacked, StandardCharsets.UTF_8);
            } catch (IllegalArgumentException | ZipException e) {
                // Names in the old DOS alphabet, as older zip programs write them.
                delete(unpacked);
                unzip(uri, unpacked, Charset.isSupported("IBM437") ? Charset.forName("IBM437") : StandardCharsets.ISO_8859_1);
            }
        } catch (IllegalArgumentException | ZipException e) {
            Log.w(TAG, "zip " + uri, e);
            throw new Refused("this .zip couldn't be unpacked. It may be damaged or need a password.");
        }
        List<String> files = filesIn(unpacked);
        boolean quest = false;
        for (String f : files)
            quest |= "qst".equals(extension(f));
        if (!quest) {
            delete(unpacked);
            throw new Refused("there is no quest (.qst) in this .zip.");
        }
        // A folder around everything adds nothing: start inside it.
        File top = unpacked;
        for (;;) {
            File[] inside = top.listFiles();
            if (inside == null || inside.length != 1 || !inside[0].isDirectory())
                break;
            top = inside[0];
        }
        File dest = files.size() == 1 ? staging : new File(staging, base.isEmpty() ? "quest" : base);
        for (String f : filesIn(top))
            move(new File(top, f), new File(dest, f));
        delete(unpacked);
    }

    private void unzip(Uri uri, File dir, Charset names) throws IOException {
        try (ZipInputStream zip = new ZipInputStream(open(uri), names)) {
            for (ZipEntry e = zip.getNextEntry(); e != null; e = zip.getNextEntry()) {
                if (e.isDirectory())
                    continue;
                // (Android puts this character where a name isn't UTF-8, instead of failing)
                if (names == StandardCharsets.UTF_8 && e.getName().indexOf('\uFFFD') >= 0)
                    throw new ZipException("names not in UTF-8");
                String path = cleanPath(e.getName());
                if (path != null && wanted(path))
                    copy(zip, new File(dir, path));
            }
        }
    }

    private InputStream open(Uri uri) throws IOException {
        InputStream in = resolver.openInputStream(uri);
        if (in == null)
            throw new IOException("no data");
        return new BufferedInputStream(in, 1 << 16);
    }

    private String displayName(Uri uri) {
        String name = null;
        try (Cursor c = resolver.query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0))
                name = c.getString(0);
        } catch (RuntimeException e) {
            Log.w(TAG, "no name for " + uri, e);
        }
        if (name == null || name.isEmpty())
            name = uri.getLastPathSegment();
        if (name == null)
            return "?";
        return name.substring(name.lastIndexOf('/') + 1);
    }

    // ---- putting it in place ----

    /** Moves what was read into "quests"; files already there with other contents only with 'replace'. */
    void commit(boolean replace) {
        List<String> files = filesIn(staging);
        Collections.sort(files, String.CASE_INSENSITIVE_ORDER);
        for (String path : files) {
            boolean ok = !replace && changed.contains(path);    // the old one stays: it's there all the same
            if (!ok) {
                try {
                    move(new File(staging, path), new File(target, path));
                    ok = true;
                } catch (IOException e) {
                    Log.w(TAG, "import of " + path, e);
                    problems.add(quoted(path) + ": it couldn't be saved.");
                }
            }
            if (ok && "qst".equals(extension(path)))
                quests.add(path);
            else if (ok)
                ++music;
        }
        delete(staging);
    }

    // ---- names ----

    private static boolean wanted(String name) {
        String ext = extension(name);
        return "qst".equals(ext) || MUSIC.contains(ext);
    }

    private static String extension(String name) {
        int dot = name.lastIndexOf('.');
        return dot < 0 ? "" : name.substring(dot + 1).toLowerCase(Locale.ROOT);
    }

    /** One file or folder name without anything a path could be made of; quests end in ".qst". */
    private static String cleanName(String name) {
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < name.length(); ++i) {
            char c = name.charAt(i);
            b.append(c < 32 || c == 127 || "/\\:*?\"<>|".indexOf(c) >= 0 ? '_' : c);
        }
        String s = b.toString().trim();
        while (s.startsWith("."))
            s = s.substring(1);
        int dot = s.lastIndexOf('.');
        String ext = dot < 0 ? "" : s.substring(dot);
        String stem = dot < 0 ? s : s.substring(0, dot);
        if (stem.length() > MAX_NAME)
            stem = stem.substring(0, MAX_NAME);
        if (ext.length() > 16)
            ext = ext.substring(0, 16);
        // the player asks for ".qst", and capitals count in file names here
        if (ext.equalsIgnoreCase(".qst"))
            ext = ".qst";
        return stem + ext;
    }

    /** A zip's path, each part cleaned; null for one that leads outside or names nothing. */
    private static String cleanPath(String path) {
        StringBuilder b = new StringBuilder();
        for (String part : path.replace('\\', '/').split("/")) {
            if (part.isEmpty() || part.equals("."))
                continue;
            if (part.equals("..") || part.equals("__MACOSX"))
                return null;
            String clean = cleanName(part);
            if (clean.isEmpty())
                return null;
            if (b.length() > 0)
                b.append('/');
            b.append(clean);
        }
        return b.length() == 0 ? null : b.toString();
    }

    static String quoted(String name) {
        return "\u201c" + name + "\u201d";
    }

    // ---- files ----

    private void copy(InputStream in, File dest) throws IOException {
        makeFolder(dest.getParentFile());
        byte[] buf = new byte[1 << 16];
        long sinceCheck = 0;
        try (OutputStream out = new FileOutputStream(dest)) {
            for (int n = in.read(buf); n >= 0; n = in.read(buf)) {
                if (sinceCheck == 0 && staging.getUsableSpace() < KEEP_FREE)
                    throw new Refused("there isn't enough free space on this device.");
                sinceCheck = sinceCheck > (1 << 22) ? 0 : sinceCheck + n;
                out.write(buf, 0, n);
            }
        } catch (IOException e) {
            dest.delete();
            throw e;
        }
    }

    private static void move(File from, File to) throws IOException {
        makeFolder(to.getParentFile());
        if (!from.renameTo(to))
            throw new IOException("cannot move to " + to);
    }

    private static void makeFolder(File dir) throws IOException {
        if (dir != null && !dir.isDirectory() && !dir.mkdirs() && !dir.isDirectory())
            throw new IOException("cannot create " + dir);
    }

    /** All files below a folder, as paths relative to it with '/'. */
    private static List<String> filesIn(File dir) {
        List<String> out = new ArrayList<>();
        list(dir, "", out);
        return out;
    }

    private static void list(File dir, String prefix, List<String> out) {
        File[] inside = dir.listFiles();
        if (inside == null)
            return;
        for (File f : inside) {
            if (f.isDirectory())
                list(f, prefix + f.getName() + "/", out);
            else
                out.add(prefix + f.getName());
        }
    }

    private static boolean sameContents(File a, File b) {
        if (a.length() != b.length())
            return false;
        try (InputStream x = new BufferedInputStream(new FileInputStream(a), 1 << 16);
             InputStream y = new BufferedInputStream(new FileInputStream(b), 1 << 16)) {
            for (;;) {
                int c = x.read();
                if (c != y.read())
                    return false;
                if (c < 0)
                    return true;
            }
        } catch (IOException e) {
            return false;
        }
    }

    private static void delete(File f) {
        File[] inside = f.listFiles();
        if (inside != null)
            for (File g : inside)
                delete(g);
        f.delete();
    }

    /** A reason the user can read. */
    private static final class Refused extends IOException {
        Refused(String why) {
            super(why);
        }
    }
}
