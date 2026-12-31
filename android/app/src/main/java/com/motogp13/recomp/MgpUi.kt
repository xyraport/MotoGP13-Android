package com.motogp13.recomp

import android.app.Activity
import android.app.Dialog
import android.content.Context
import android.content.DialogInterface
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.ColorFilter
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PixelFormat
import android.graphics.Shader
import android.graphics.Typeface
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.Drawable
import android.graphics.drawable.ShapeDrawable
import android.graphics.drawable.shapes.PathShape
import android.os.Build
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.Window
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.core.graphics.PathParser
import kotlin.math.roundToInt

/** The racing look shared by the pause menu and the graphics panel. */
object MgpUi {
    val CYAN = Color.rgb(98, 216, 245)
    val MUTED = Color.rgb(154, 168, 184)
    const val WRAP = ViewGroup.LayoutParams.WRAP_CONTENT
    const val FILL = ViewGroup.LayoutParams.MATCH_PARENT

    fun px(c: Context, value: Int) = (value * c.resources.displayMetrics.density).roundToInt()

    private fun face(c: Context, file: String, weight: Int): Typeface =
        if (Build.VERSION.SDK_INT >= 26) {
            Typeface.Builder(c.assets, "fonts/$file").setFontVariationSettings("'wght' $weight").build() ?: Typeface.DEFAULT_BOLD
        } else {
            Typeface.DEFAULT_BOLD
        }

    fun text(c: Context, value: String, size: Float, tint: Int = Color.WHITE, title: Boolean = false, caps: Boolean = true) =
        TextView(c).apply {
            text = value
            textSize = size
            setTextColor(tint)
            typeface = if (title) face(c, "orbitron.ttf", 800) else face(c, "rajdhani.ttf", 700)
            isAllCaps = caps
            includeFontPadding = false
        }

    fun icon(c: Context, data: String, tint: Int) = ImageView(c).apply {
        val path = PathParser.createPathFromPathData(data)
        path.fillType = Path.FillType.EVEN_ODD
        setImageDrawable(ShapeDrawable(PathShape(path, 24f, 24f)).apply { paint.color = tint })
    }

    private fun cutRect(w: Float, h: Float, cut: Float, inset: Float) = Path().apply {
        moveTo(inset + cut, inset)
        lineTo(w - inset - cut, inset)
        lineTo(w - inset, inset + cut)
        lineTo(w - inset, h - inset - cut)
        lineTo(w - inset - cut, h - inset)
        lineTo(inset + cut, h - inset)
        lineTo(inset, h - inset - cut)
        lineTo(inset, inset + cut)
        close()
    }

    /** A plate with its corners cut off; rows and buttons. */
    class Plate(private val fill: Int, private val edge: Int, private val cut: Float, private val line: Float) : Drawable() {
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        override fun draw(canvas: Canvas) {
            val path = cutRect(bounds.width().toFloat(), bounds.height().toFloat(), cut, line)
            paint.style = Paint.Style.FILL
            paint.color = fill
            canvas.drawPath(path, paint)
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = line
            paint.color = edge
            canvas.drawPath(path, paint)
        }
        override fun setAlpha(value: Int) = Unit
        override fun setColorFilter(filter: ColorFilter?) = Unit
        @Deprecated("Deprecated in Java")
        override fun getOpacity(): Int = PixelFormat.TRANSLUCENT
    }

    /** The panel: cut corners, a hatched header and a glowing line under it. */
    private class Frame(private val dp: Float, private val head: Float) : Drawable() {
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        override fun draw(canvas: Canvas) {
            val w = bounds.width().toFloat()
            val h = bounds.height().toFloat()
            val outline = cutRect(w, h, 16 * dp, dp)
            paint.shader = null
            paint.style = Paint.Style.FILL
            paint.color = Color.argb(242, 24, 31, 42)
            canvas.drawPath(outline, paint)
            canvas.save()
            canvas.clipPath(outline)
            paint.color = Color.argb(120, 10, 14, 22)
            canvas.drawRect(0f, 0f, w, head, paint)
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = dp
            paint.color = Color.argb(28, 255, 255, 255)
            var x = 0f
            while (x < w + head) {
                canvas.drawLine(x, 0f, x - head, head, paint)
                x += 6 * dp
            }
            paint.strokeWidth = 4 * dp
            paint.color = Color.argb(90, 150, 180, 200)
            var s = w - 110 * dp
            while (s < w - 20 * dp) {
                canvas.drawLine(s + 6 * dp, head + 3 * dp, s, head + 10 * dp, paint)
                s += 9 * dp
            }
            paint.strokeWidth = 2 * dp
            paint.shader = LinearGradient(0f, head, w, head,
                intArrayOf(Color.argb(60, 98, 216, 245), CYAN, Color.argb(60, 98, 216, 245)), null, Shader.TileMode.CLAMP)
            canvas.drawLine(0f, head, w, head, paint)
            paint.shader = null
            canvas.restore()
            paint.strokeWidth = 1.5f * dp
            paint.color = Color.rgb(92, 120, 140)
            canvas.drawPath(outline, paint)
        }
        override fun setAlpha(value: Int) = Unit
        override fun setColorFilter(filter: ColorFilter?) = Unit
        @Deprecated("Deprecated in Java")
        override fun getOpacity(): Int = PixelFormat.TRANSLUCENT
    }

    /** A slider over `stops` fixed positions. */
    class Slider(c: Context, private val stops: Int, private var index: Int, private val changed: (Int) -> Unit) : View(c) {
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        private val dp = c.resources.displayMetrics.density
        override fun onDraw(canvas: Canvas) {
            val pad = 12 * dp
            val y = height / 2f
            val span = width - 2 * pad
            val at = pad + span * index / (stops - 1)
            paint.style = Paint.Style.FILL
            paint.color = Color.rgb(62, 74, 90)
            canvas.drawRect(pad, y - 2 * dp, pad + span, y + 2 * dp, paint)
            for (i in 0 until stops) {
                val x = pad + span * i / (stops - 1)
                canvas.drawRect(x - dp, y - 5 * dp, x + dp, y + 5 * dp, paint)
            }
            paint.color = CYAN
            canvas.drawRect(pad, y - 2 * dp, at, y + 2 * dp, paint)
            canvas.drawCircle(at, y, 6 * dp, paint)
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = 1.5f * dp
            canvas.drawCircle(at, y, 10 * dp, paint)
        }
        override fun onTouchEvent(event: MotionEvent): Boolean {
            if (event.action != MotionEvent.ACTION_DOWN && event.action != MotionEvent.ACTION_MOVE) return true
            parent?.requestDisallowInterceptTouchEvent(true)
            val pad = 12 * dp
            val next = ((event.x - pad) / (width - 2 * pad) * (stops - 1)).roundToInt().coerceIn(0, stops - 1)
            if (next != index) {
                index = next
                invalidate()
                changed(next)
            }
            return true
        }
    }

    /** An on/off pill. */
    class Toggle(c: Context, private var checked: Boolean, private val changed: (Boolean) -> Unit) : View(c) {
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        private val dp = c.resources.displayMetrics.density
        fun flip() {
            checked = !checked
            invalidate()
            changed(checked)
        }
        override fun onDraw(canvas: Canvas) {
            val h = height.toFloat()
            val w = width.toFloat()
            paint.style = Paint.Style.FILL
            paint.color = if (checked) Color.argb(110, 98, 216, 245) else Color.rgb(42, 51, 64)
            canvas.drawRoundRect(dp, dp, w - dp, h - dp, h / 2, h / 2, paint)
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = 1.5f * dp
            paint.color = if (checked) CYAN else Color.rgb(84, 98, 116)
            canvas.drawRoundRect(dp, dp, w - dp, h - dp, h / 2, h / 2, paint)
            paint.style = Paint.Style.FILL
            paint.color = if (checked) CYAN else Color.rgb(170, 180, 192)
            canvas.drawCircle(if (checked) w - h / 2 else h / 2, h / 2, h / 2 - 4 * dp, paint)
        }
    }

    /** Builds the dialog with its header; rows go into the returned column. */
    fun panel(activity: Activity, iconData: String, title: String, subtitle: String): Pair<Dialog, LinearLayout> {
        val dialog = Dialog(activity)
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE)
        val column = LinearLayout(activity).apply {
            orientation = LinearLayout.VERTICAL
            background = Frame(activity.resources.displayMetrics.density, px(activity, 58).toFloat())
            setPadding(px(activity, 22), 0, px(activity, 22), px(activity, 12))
        }
        val head = LinearLayout(activity).apply { gravity = Gravity.CENTER_VERTICAL }
        head.addView(icon(activity, iconData, CYAN),
            LinearLayout.LayoutParams(px(activity, 26), px(activity, 26)).apply { marginEnd = px(activity, 14) })
        val titles = LinearLayout(activity).apply { orientation = LinearLayout.VERTICAL }
        titles.addView(text(activity, title, 18f, title = true))
        titles.addView(text(activity, subtitle, 12f, MUTED).apply { setPadding(0, px(activity, 4), 0, 0) })
        head.addView(titles)
        column.addView(head, LinearLayout.LayoutParams(FILL, px(activity, 58)))
        return dialog to column
    }

    fun show(activity: Activity, dialog: Dialog, column: LinearLayout, widthDp: Int, onClose: () -> Unit) {
        dialog.setContentView(ScrollView(activity).apply { addView(column) })
        dialog.setOnDismissListener { onClose() }
        dialog.window?.setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
        dialog.show()
        val width = minOf(px(activity, widthDp), (activity.resources.displayMetrics.widthPixels * 0.92f).toInt())
        dialog.window?.setLayout(width, WRAP)
    }

    fun pauseMenu(activity: Activity, rows: List<Pair<String, (DialogInterface) -> Unit>>, onClose: () -> Unit) {
        val play = "M8,5v14l11,-7z"
        val gamepad = "M21,6H3C1.9,6 1,6.9 1,8v8c0,1.1 0.9,2 2,2h18c1.1,0 2,-0.9 2,-2V8C23,6.9 22.1,6 21,6zM11,13H8v3H6v-3H3v-2h3V8h2v3h3V13zM14,12h3v3h-3zM18,9h3v3h-3z"
        val eye = "M12,6c4,0 7.3,2.3 9,6c-1.7,3.7 -5,6 -9,6s-7.3,-2.3 -9,-6C4.7,8.3 8,6 12,6zM9,9h6v6H9zM3,3h2l16,18h-2z"
        val tune = "M3,17v2h6v-2H3zM3,5v2h10V5H3zM13,21v-2h8v-2h-8v-2h-2v6H13zM7,9v2H3v2h4v2h2V9H7zM21,13v-2H11v2H21zM15,9h2V7h4V5h-4V3h-2V9z"
        val gauge = "M2,19C2,13 6,7 12,7s10,6 10,12h-3c0,-4 -3,-9 -7,-9s-7,5 -7,9zM15,11l-2,8h-3z"
        val exit = "M10,17l5,-5l-5,-5v3H3v4h7zM9,3h10c1.1,0 2,0.9 2,2v14c0,1.1 -0.9,2 -2,2H9v-4h2v2h8V5h-8v2H9z"
        val gear = "M10,2h4l0.6,3l2.6,-1.6l2.8,2.8L18.4,9l3.6,1v4l-3.6,1l1.6,2.8l-2.8,2.8L14.6,19L14,22h-4l-0.6,-3l-2.6,1.6L4,17.8L5.6,15L2,14v-4l3.6,-1L4,6.2l2.8,-2.8L9.4,5zM9,9h6v6H9z"
        val icons = mapOf(
            activity.getString(R.string.resume) to play,
            activity.getString(R.string.edit_controls) to gamepad,
            activity.getString(R.string.hide_touch_controls) to eye,
            activity.getString(R.string.show_touch_controls) to eye,
            activity.getString(R.string.disable_gamepad) to gamepad,
            activity.getString(R.string.enable_gamepad) to gamepad,
            activity.getString(R.string.qg_menu) to tune,
            activity.getString(R.string.hud_menu) to gauge,
            activity.getString(R.string.quit) to exit,
        )
        val (dialog, column) = panel(activity, gear, "Settings", "MotoGP 13")
        val dp = activity.resources.displayMetrics.density
        rows.forEachIndexed { index, entry ->
            val quits = entry.first == activity.getString(R.string.quit)
            val tint = if (quits) Color.rgb(255, 128, 128) else Color.WHITE
            val row = LinearLayout(activity).apply {
                gravity = Gravity.CENTER_VERTICAL
                setPadding(px(activity, 14), 0, px(activity, 14), 0)
                background = when {
                    quits -> Plate(Color.argb(55, 255, 70, 70), Color.argb(150, 255, 100, 100), 8 * dp, dp)
                    index == 0 -> Plate(Color.argb(60, 98, 216, 245), CYAN, 8 * dp, 1.5f * dp)
                    else -> Plate(Color.argb(24, 255, 255, 255), Color.argb(55, 160, 200, 220), 8 * dp, dp)
                }
                isClickable = true
                isFocusable = true
                setOnClickListener {
                    dialog.dismiss()
                    entry.second(dialog)
                }
            }
            row.addView(icon(activity, icons[entry.first] ?: play, if (quits) tint else CYAN),
                LinearLayout.LayoutParams(px(activity, 17), px(activity, 17)).apply { marginEnd = px(activity, 12) })
            row.addView(text(activity, entry.first, 15f, tint))
            column.addView(row, LinearLayout.LayoutParams(FILL, px(activity, 34)).apply { topMargin = px(activity, 6) })
        }
        show(activity, dialog, column, 440, onClose)
    }
}
