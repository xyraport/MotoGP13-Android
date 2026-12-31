package com.motogp13.recomp

import android.app.Activity
import android.content.Intent
import android.graphics.Color
import android.view.Gravity
import android.view.View
import android.widget.LinearLayout

/**
 * Graphics settings reachable from the pause menu. Only the ones MotoGP 13 acts on are
 * shown. The renderer reads them as a run starts, so "Apply & restart" hands them to the
 * launcher and starts the game again.
 */
object QuickGraphics {

    const val EXTRA_RELAUNCH = "mgp13.relaunch"
    private const val X_SCALE = "gfx_scale"
    private const val X_HALF = "gfx_half"
    private const val X_FPS = "gfx_fps"
    private const val X_FSR = "gfx_fsr"
    private const val X_HEAT = "gfx_heat"

    /** Shows the panel; `onApply` runs after the relaunch has been requested. */
    fun show(activity: Activity, prefs: Prefs, onApply: () -> Unit, onClose: () -> Unit) {
        val now = if (prefs.renderScale == 1 && prefs.renderHalf > 0f) prefs.renderHalf else prefs.renderScale.toFloat()
        var resolution = now
        var fps = prefs.fpsLimit
        var fsr = prefs.fsr
        var heat = prefs.heatScale

        fun px(value: Int) = MgpUi.px(activity, value)
        val dp = activity.resources.displayMetrics.density
        val tune = "M3,17v2h6v-2H3zM3,5v2h10V5H3zM13,21v-2h8v-2h-8v-2h-2v6H13zM7,9v2H3v2h4v2h2V9H7zM21,13v-2H11v2H21zM15,9h2V7h4V5h-4V3h-2V9z"
        val (dialog, column) = MgpUi.panel(activity, tune, "Graphics & Performance", "Settings \u2022 engine restart required")
        fun add(view: View, height: Int, top: Int) =
            column.addView(view, LinearLayout.LayoutParams(MgpUi.FILL, height).apply { topMargin = px(top) })

        fun slider(title: String, stops: List<String>, start: Int, changed: (Int) -> Unit) {
            val row = LinearLayout(activity).apply { gravity = Gravity.CENTER_VERTICAL }
            val label = MgpUi.text(activity, "$title: ${stops[start]}", 14f, MgpUi.MUTED)
            row.addView(label, LinearLayout.LayoutParams(0, MgpUi.WRAP, 1f))
            row.addView(MgpUi.Slider(activity, stops.size, start) { index ->
                label.text = "$title: ${stops[index]}"
                changed(index)
            }, LinearLayout.LayoutParams(0, px(34), 1.4f))
            add(row, MgpUi.WRAP, 8)
        }
        fun toggle(title: String, current: Boolean, changed: (Boolean) -> Unit) {
            val row = LinearLayout(activity).apply { gravity = Gravity.CENTER_VERTICAL }
            row.addView(MgpUi.text(activity, title, 14f, caps = false), LinearLayout.LayoutParams(0, MgpUi.WRAP, 1f))
            val pill = MgpUi.Toggle(activity, current, changed)
            row.addView(pill, LinearLayout.LayoutParams(px(42), px(22)))
            row.setOnClickListener { pill.flip() }
            add(row, px(34), 2)
        }

        val values = listOf(0.5f, 1f, 1.5f, 2f)
        slider("Internal resolution", listOf("0.5x", "1x", "1.5x", "2x"), values.indexOf(now).let { if (it < 0) 1 else it }) { resolution = values[it] }
        val rates = listOf(30, 35, 40, 45, 50, 55, 60)
        slider("Frame rate limit", rates.map { "$it" }, rates.indexOf(fps).let { if (it < 0) rates.size - 1 else it }) { fps = rates[it] }
        toggle("FSR upscaler", fsr) { fsr = it }
        toggle("Lower the picture as the phone heats", heat) { heat = it }
        add(MgpUi.text(activity, "Applying restarts the game. Your saves are kept.", 11f, MgpUi.MUTED, caps = false), MgpUi.WRAP, 8)

        val buttons = LinearLayout(activity).apply { gravity = Gravity.END }
        fun button(title: String, tint: Int, fill: Int, edge: Int) =
            MgpUi.text(activity, title, 14f, tint).apply {
                gravity = Gravity.CENTER
                background = MgpUi.Plate(fill, edge, 9 * dp, 1.5f * dp)
                setPadding(px(22), 0, px(22), 0)
            }
        val cancel = button("Cancel", Color.rgb(240, 190, 120), Color.argb(70, 120, 96, 70), Color.rgb(130, 110, 90))
        cancel.setOnClickListener { dialog.dismiss() }
        val go = button("Apply & restart", Color.WHITE, Color.argb(120, 30, 120, 180), MgpUi.CYAN)
        go.setOnClickListener {
            val half = if (resolution == 0.5f || resolution == 1.5f) resolution else 0f
            val intent = Intent(activity, LauncherActivity::class.java)
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP)
                .putExtra(EXTRA_RELAUNCH, true)
                .putExtra(X_SCALE, if (half > 0f) 1 else resolution.toInt()).putExtra(X_HALF, half)
                .putExtra(X_FPS, fps).putExtra(X_FSR, fsr).putExtra(X_HEAT, heat)
            activity.startActivity(intent)
            dialog.dismiss()
            onApply()
        }
        buttons.addView(cancel, LinearLayout.LayoutParams(MgpUi.WRAP, px(36)))
        buttons.addView(go, LinearLayout.LayoutParams(MgpUi.WRAP, px(36)).apply { marginStart = px(12) })
        add(buttons, MgpUi.WRAP, 10)

        MgpUi.show(activity, dialog, column, 540, onClose)
    }

    /** In the launcher: store what the match sent. True when this intent asked for a relaunch. */
    fun takeRelaunch(intent: Intent?, prefs: Prefs): Boolean {
        if (intent == null || !intent.getBooleanExtra(EXTRA_RELAUNCH, false)) return false
        intent.removeExtra(EXTRA_RELAUNCH)
        if (intent.hasExtra(X_SCALE)) {
            prefs.renderScale = intent.getIntExtra(X_SCALE, prefs.renderScale)
            prefs.renderHalf = intent.getFloatExtra(X_HALF, prefs.renderHalf)
            prefs.fpsLimit = intent.getIntExtra(X_FPS, prefs.fpsLimit)
            prefs.fsr = intent.getBooleanExtra(X_FSR, prefs.fsr)
            prefs.heatScale = intent.getBooleanExtra(X_HEAT, prefs.heatScale)
            prefs.preset = DeviceProfile.PRESET_CUSTOM
        }
        return true
    }
}
