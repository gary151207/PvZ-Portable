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

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;
import android.view.View;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;

/**
 * Launcher activity that installs bundled game resources (if needed) before
 * starting the SDL game activity.
 */
public class ResourceSetupActivity extends Activity {
    private static final String TAG = "PvZSetup";

    private TextView statusText;
    private ProgressBar progressBar;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_resource_setup);

        statusText = findViewById(R.id.setup_status_text);
        progressBar = findViewById(R.id.setup_progress_bar);

        File extDir = getExternalFilesDir(null);
        if (extDir != null && !extDir.exists()) {
            extDir.mkdirs();
        }

        new Thread(() -> {
            try {
                BundledResources.syncIfNeeded(getApplicationContext(), extDir, message ->
                    runOnUiThread(() -> statusText.setText(message))
                );
                runOnUiThread(() -> {
                    if (BundledResources.hasGameResources(extDir)) {
                        launchGame();
                    } else {
                        openImport();
                    }
                });
            } catch (Exception e) {
                Log.e(TAG, "Bundled resource setup failed", e);
                runOnUiThread(() -> {
                    progressBar.setVisibility(View.GONE);
                    statusText.setText(getString(R.string.setup_failed, e.getMessage()));
                    Toast.makeText(getApplicationContext(),
                        getString(R.string.setup_failed, e.getMessage()), Toast.LENGTH_LONG).show();
                    openImport();
                });
            }
        }, "pvz-resource-setup").start();
    }

    private void launchGame() {
        startActivity(new Intent(this, PvZPortableActivity.class));
        finish();
    }

    private void openImport() {
        startActivity(new Intent(this, ResourceImportActivity.class));
        finish();
    }
}
