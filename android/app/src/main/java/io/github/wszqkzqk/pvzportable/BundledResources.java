/*
 * Copyright (C) 2026 Zhou Qiankang <wszqkzqk@qq.com>
 *
 * SPDX-License-Identifier: LGPL-3.0-or-later
 *
 * This file is part of PvZ-Portable.
 *
 * PvZ-Portable is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * PvZ-Portable is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with PvZ-Portable. If not, see <https://www.gnu.org/licenses/>.
 */

package io.github.wszqkzqk.pvzportable;

import android.content.Context;
import android.content.res.AssetManager;

import java.io.BufferedOutputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

/**
 * Installs game resources bundled inside the APK assets into the app's
 * external files directory, where the native game expects them.
 */
public final class BundledResources {
    public interface ProgressListener {
        void onProgress(String message);
    }

    private static final String VERSION_ASSET = "game_resources.version";
    private static final String MARKER_FILE = ".bundled_resources.version";
    private static final String MAIN_PAK = "main.pak";
    private static final String PROPERTIES_DIR = "properties";
    private static final int BUFFER_SIZE = 65536;

    private BundledResources() {
    }

    public static boolean hasGameResources(File gameDir) {
        if (gameDir == null || !gameDir.isDirectory()) {
            return false;
        }
        File pak = new File(gameDir, MAIN_PAK);
        File props = new File(gameDir, PROPERTIES_DIR);
        return pak.exists() && props.isDirectory();
    }

    /**
     * Returns the resource version baked into this APK, or null when the APK
     * was built without bundled resources.
     */
    public static String readBundledVersion(Context context) {
        try (InputStream is = context.getAssets().open(VERSION_ASSET)) {
            return readText(is).trim();
        } catch (IOException e) {
            return null;
        }
    }

    /**
     * Extracts bundled resources when they are missing or when the bundled
     * version differs from the one already installed. Existing save data
     * (userdata/) is never touched.
     */
    public static void syncIfNeeded(Context context, File gameDir, ProgressListener listener) throws IOException {
        if (gameDir == null) {
            throw new IOException("External files directory is unavailable");
        }
        String bundledVersion = readBundledVersion(context);
        if (bundledVersion == null || bundledVersion.isEmpty()) {
            return;
        }

        File marker = new File(gameDir, MARKER_FILE);
        if (hasGameResources(gameDir) && marker.isFile()) {
            String installedVersion = readFileText(marker).trim();
            if (bundledVersion.equals(installedVersion)) {
                return;
            }
        }

        if (!gameDir.exists() && !gameDir.mkdirs()) {
            throw new IOException("Cannot create resource directory: " + gameDir);
        }
        if (listener != null) {
            listener.onProgress("Preparing game resources...");
        }

        AssetManager assets = context.getAssets();

        File pakOutput = new File(gameDir, MAIN_PAK);
        File pakTemp = new File(gameDir, MAIN_PAK + ".tmp");
        copyAsset(assets, MAIN_PAK, pakTemp);
        if (pakOutput.exists() && !pakOutput.delete()) {
            pakTemp.delete();
            throw new IOException("Cannot replace " + pakOutput);
        }
        if (!pakTemp.renameTo(pakOutput)) {
            copyFile(pakTemp, pakOutput);
            pakTemp.delete();
        }

        File propertiesDir = new File(gameDir, PROPERTIES_DIR);
        if (!propertiesDir.exists() && !propertiesDir.mkdirs()) {
            throw new IOException("Cannot create properties directory: " + propertiesDir);
        }
        copyAssetDirectory(assets, PROPERTIES_DIR, propertiesDir);

        // The marker is written last so a failed copy is retried next launch.
        writeText(marker, bundledVersion + "\n");
    }

    /**
     * Marks the current resources as matching the bundled version so that a
     * manual import is not overwritten on the next launch.
     */
    public static void markCurrentBundledVersion(Context context, File gameDir) {
        if (gameDir == null) {
            return;
        }
        String bundledVersion = readBundledVersion(context);
        if (bundledVersion == null || bundledVersion.isEmpty()) {
            return;
        }
        try {
            writeText(new File(gameDir, MARKER_FILE), bundledVersion + "\n");
        } catch (IOException ignored) {
        }
    }

    private static void copyAssetDirectory(AssetManager assets, String assetPath, File destDir) throws IOException {
        String[] children = assets.list(assetPath);
        if (children == null) {
            return;
        }
        for (String child : children) {
            String childAssetPath = assetPath + "/" + child;
            File childDest = new File(destDir, child);
            String[] grandChildren = assets.list(childAssetPath);
            if (grandChildren != null && grandChildren.length > 0) {
                if (!childDest.exists() && !childDest.mkdirs()) {
                    throw new IOException("Cannot create directory: " + childDest);
                }
                copyAssetDirectory(assets, childAssetPath, childDest);
            } else {
                copyAsset(assets, childAssetPath, childDest);
            }
        }
    }

    private static void copyAsset(AssetManager assets, String assetPath, File destFile) throws IOException {
        try (InputStream is = assets.open(assetPath);
             OutputStream os = new BufferedOutputStream(new FileOutputStream(destFile), BUFFER_SIZE)) {
            copyStream(is, os);
        }
    }

    private static void copyFile(File source, File dest) throws IOException {
        try (InputStream is = new FileInputStream(source);
             OutputStream os = new BufferedOutputStream(new FileOutputStream(dest), BUFFER_SIZE)) {
            copyStream(is, os);
        }
    }

    private static void copyStream(InputStream is, OutputStream os) throws IOException {
        byte[] buffer = new byte[BUFFER_SIZE];
        int read;
        while ((read = is.read(buffer)) > 0) {
            os.write(buffer, 0, read);
        }
    }

    private static String readText(InputStream is) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[1024];
        int read;
        while ((read = is.read(buffer)) > 0) {
            out.write(buffer, 0, read);
        }
        return out.toString(StandardCharsets.UTF_8.name());
    }

    private static String readFileText(File file) throws IOException {
        try (InputStream is = new FileInputStream(file)) {
            return readText(is);
        }
    }

    private static void writeText(File file, String text) throws IOException {
        try (OutputStream os = new FileOutputStream(file)) {
            os.write(text.getBytes(StandardCharsets.UTF_8));
        }
    }
}
