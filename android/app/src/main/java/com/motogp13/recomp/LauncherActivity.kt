package com.motogp13.recomp

import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.view.WindowManager
import android.webkit.JavascriptInterface
import android.webkit.WebView
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.activity.OnBackPressedCallback
import androidx.appcompat.app.AppCompatActivity
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import org.json.JSONObject

/** RAW613: the WebView front page. Settings and game data live here; MainActivity only starts the game. */
class LauncherActivity : AppCompatActivity() {
    private lateinit var web: WebView
    private lateinit var prefs: Prefs

    private val createBackup = registerForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri ->
        if (uri != null) backupTo(uri)
    }
    private val openBackup = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) confirmRestore { contentResolver.openInputStream(uri) }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        prefs = Prefs(this)
        loadNative()
        try { DeviceProfile.ensurePreset(this, prefs) } catch (_: Throwable) {}
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            window.attributes = window.attributes.apply {
                layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
            }
        }
        web = WebView(this)
        web.settings.javaScriptEnabled = true
        web.settings.domStorageEnabled = true
        web.settings.textZoom = 100
        web.setBackgroundColor(0xFF0B0D12.toInt())
        web.addJavascriptInterface(Bridge(), "AndroidBridge")
        web.loadUrl("file:///android_asset/launcher/index.html")
        setContentView(web)
        if (QuickGraphics.takeRelaunch(intent, prefs)) startRace(true)
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
                web.evaluateJavascript("back()") { handled -> if (handled != "true") finish() }
            }
        })
    }

    override fun onResume() {
        super.onResume()
        web.evaluateJavascript("window.refresh && refresh()", null)
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (!hasFocus) return
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowInsetsControllerCompat(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }
    }

    private fun flag(value: Boolean) = if (value) "1" else "0"

    private fun open(intent: Intent) = runOnUiThread { startActivity(intent) }

    private fun toast(text: String) = runOnUiThread { Toast.makeText(this, text, Toast.LENGTH_LONG).show() }

    private var nativeReady = false
    private var starting = false

    private fun loadNative() {
        nativeReady = NativeBridge.load()
        if (!nativeReady) return
        try {
            NativeBridge.nativeInit(
                filesDir.absolutePath,
                (getExternalFilesDir(null) ?: filesDir).absolutePath,
                cacheDir.absolutePath,
                applicationInfo.nativeLibraryDir,
                null,
            )
        } catch (error: Throwable) {
            nativeReady = false
            NativeBridge.noteInitFailure(error.message ?: error.toString())
        }
    }

    private fun installed(): Boolean {
        if (!nativeReady) return false
        return try {
            if (prefs.gameDirectory.isNotEmpty() && NativeBridge.nativeGameInstalled(prefs.gameDirectory)) {
                true
            } else {
                val found = GameFolder.autoDetect(this)?.absolutePath
                if (found != null && NativeBridge.nativeGameInstalled(found)) {
                    prefs.gameDirectory = found
                    true
                } else {
                    false
                }
            }
        } catch (_: Throwable) {
            false
        }
    }

    /** RAW614 race: PLAY starts the game from here; the old menu is never opened. */
    private fun startRace(waitForOldRun: Boolean) {
        if (!nativeReady) {
            toast("Cannot load the game library: " + (NativeBridge.loadError() ?: "unknown"))
            return
        }
        if (starting) return
        if (!installed()) {
            startActivity(Intent(this, InstallActivity::class.java))
            return
        }
        starting = true
        Trail.note(this, "RAW614 race")
        Trail.clear(this)
        launchWhenReady(waitForOldRun, 0)
    }

    private fun launchWhenReady(waitForOldRun: Boolean, attempt: Int) {
        if (waitForOldRun && SaveBackup.gameRunning(this) && attempt < 40) {
            window.decorView.postDelayed({ launchWhenReady(true, attempt + 1) }, 100)
            return
        }
        val context = applicationContext
        val backup = Thread {
            try { SaveBackup.automatic(context, prefs) } catch (_: Throwable) {}
        }
        backup.start()
        backup.join(3000)
        starting = false
        GameActivity.start(this)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        if (QuickGraphics.takeRelaunch(intent, prefs)) startRace(true)
    }

    private fun backupTo(uri: Uri) {
        val saves = SaveBackup.savesDir(this, prefs)
        Thread {
            try {
                val count = contentResolver.openOutputStream(uri)?.use { SaveBackup.write(saves, it) }
                    ?: throw IllegalStateException("cannot write there")
                toast("Backup done: $count files")
            } catch (t: Throwable) {
                toast("Backup failed: ${t.message}")
            }
        }.start()
    }

    private fun confirmRestore(open: () -> java.io.InputStream?) {
        if (SaveBackup.gameRunning(this)) {
            toast("Close the game first")
            return
        }
        AlertDialog.Builder(this)
            .setMessage("Replace the current save with this backup?")
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Restore") { _, _ ->
                val saves = SaveBackup.savesDir(this, prefs)
                Thread {
                    try {
                        val count = open()?.use { SaveBackup.restore(saves, it) }
                            ?: throw IllegalStateException("cannot read the backup")
                        toast("Restore done: $count files")
                    } catch (t: Throwable) {
                        toast("Restore failed: ${t.message}")
                    }
                }.start()
            }
            .show()
    }

    inner class Bridge {
        @JavascriptInterface
        fun get(): String = JSONObject()
            .put("touch", flag(prefs.touchControls))
            .put("gamepad", flag(prefs.gamepadEnabled))
            .put("vibration", flag(prefs.vibration))
            .put("audio", flag(prefs.audioEnabled))
            .put("scale", prefs.sceneScalePercent.toString())
            .put("res", Math.round(prefs.resolutionScale * 100).toString())
            .put("fsr", flag(prefs.fsr))
            .put("sharp", String.format(java.util.Locale.US, "%.1f", prefs.fsrSharpness))
            .put("msaa", flag(prefs.multisampling))
            .put("hud", flag(prefs.hudLevel != Prefs.HUD_OFF))
            .put("preset", prefs.preset)
            .put("mult", if (prefs.renderScale == 1 && prefs.renderHalf > 0f) prefs.renderHalf.toString() else prefs.renderScale.toString())
            .put("fps", prefs.fpsLimit.toString())
            .put("gen", flag(prefs.frameGeneration))
            .put("wide", flag(prefs.widescreen))
            .put("heat", flag(prefs.heatScale))
            .put("load", flag(prefs.loadScale))
            .put("lowmem", flag(prefs.lowMemory))
            .put("hint", flag(prefs.perfHint))
            .put("warm", flag(prefs.prewarmAllShaders))
            .put("p2", flag(prefs.padAsPlayer2))
            .put("dir", prefs.gameDirectory)
            .put("installed", flag(installed()))
            .toString()

        @JavascriptInterface
        fun set(key: String, value: String) {
            val on = value == "1"
            if (key in setOf("scale", "fsr", "msaa", "fps", "heat", "load", "lowmem")) {
                prefs.preset = DeviceProfile.PRESET_CUSTOM
            }
            when (key) {
                "touch" -> prefs.touchControls = on
                "gamepad" -> prefs.gamepadEnabled = on
                "vibration" -> prefs.vibration = on
                "audio" -> prefs.audioEnabled = on
                "scale" -> value.toIntOrNull()?.let { prefs.sceneScalePercent = it }
                "res" -> value.toIntOrNull()?.let { prefs.resolutionScale = it / 100f }
                "fsr" -> prefs.fsr = on
                "sharp" -> value.toFloatOrNull()?.let { prefs.fsrSharpness = it }
                "msaa" -> prefs.multisampling = on
                "hud" -> prefs.hudLevel = if (on) Prefs.HUD_NORMAL else Prefs.HUD_OFF
                "preset" -> DeviceProfile.Tier.values().firstOrNull { it.name == value }
                    ?.let { DeviceProfile.apply(prefs, it) }
                "mult" -> { val half = if (value == "0.5" || value == "1.5") value.toFloat() else 0f; prefs.renderScale = if (half > 0f) 1 else (value.toIntOrNull() ?: 1); prefs.renderHalf = half }
                "fps" -> value.toIntOrNull()?.let { prefs.fpsLimit = it }
                "gen" -> prefs.frameGeneration = on
                "wide" -> prefs.widescreen = on
                "heat" -> prefs.heatScale = on
                "load" -> prefs.loadScale = on
                "lowmem" -> prefs.lowMemory = on
                "hint" -> prefs.perfHint = on
                "warm" -> prefs.prewarmAllShaders = on
                "p2" -> prefs.padAsPlayer2 = on
            }
        }

        @JavascriptInterface
        fun play() = runOnUiThread { startRace(false) }

        @JavascriptInterface
        fun folder() = open(Intent(this@LauncherActivity, GameFolderActivity::class.java))

        @JavascriptInterface
        fun install() = open(Intent(this@LauncherActivity, InstallActivity::class.java))

        @JavascriptInterface
        fun access() = runOnUiThread {
            val intent = GameFolder.accessIntent(this@LauncherActivity)
            if (GameFolder.hasAccess(this@LauncherActivity)) {
                toast("File access already allowed")
            } else if (intent != null) {
                try { startActivity(intent) } catch (_: Throwable) { toast("Cannot open the permission screen") }
            } else {
                requestPermissions(GameFolder.legacyPermissions, 1)
            }
        }

        @JavascriptInterface
        fun backup() = runOnUiThread {
            if (SaveBackup.packages(SaveBackup.savesDir(this@LauncherActivity, prefs)).isEmpty()) toast("No save data yet")
            else createBackup.launch("motogp13-saves.zip")
        }

        @JavascriptInterface
        fun restore() = runOnUiThread { openBackup.launch(arrayOf("application/zip", "application/octet-stream")) }

        @JavascriptInterface
        fun restoreAuto() = runOnUiThread {
            val newest = SaveBackup.automaticBackups(this@LauncherActivity).firstOrNull()
            if (newest == null) toast("No auto backup yet") else confirmRestore { newest.inputStream() }
        }

        @JavascriptInterface
        fun controls() = open(Intent(this@LauncherActivity, ControlsEditorActivity::class.java))

        @JavascriptInterface
        fun log() = runOnUiThread {
            Diagnostics.export(this@LauncherActivity, "") { done ->
                runOnUiThread { if (!isFinishing && !isDestroyed) showReportResult(this@LauncherActivity, done) }
            }
        }
    }
}