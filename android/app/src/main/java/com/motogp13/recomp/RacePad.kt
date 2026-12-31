package com.motogp13.recomp

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.DashPathEffect
import android.graphics.Paint
import android.graphics.Path
import android.view.MotionEvent
import android.view.View
import kotlin.math.abs
import kotlin.math.hypot

/** RAW611: the MotoGP race controls. Positions are in pixels of a 2712x1220 screen. */
class RacePad(private val view: View, private val haptic: () -> Unit) {

    var active = false

    private class Layer(val path: Path, val color: Int, val width: Float, val fill: Boolean = false)

    private class Key(
        val id: String, var x: Float, var y: Float, val r: Float, val anchor: Int,
        val icon: List<Layer>, val scale: Float,
        val bits: Int = 0, val lt: Int = 0, val rt: Int = 0, val steer: Float = 0f,
        val lean: Float = 0f, val ring: Int = Color.WHITE, var label: String = "",
    ) {
        val homeX = x
        val homeY = y
        var size = 1f
    }

    private val red = Color.rgb(255, 77, 61)
    private val amber = Color.rgb(255, 176, 32)
    private val blue = Color.rgb(63, 182, 255)

    private fun line(d: String, color: Int = Color.WHITE, width: Float = 6f) = Layer(parse(d), color, width)
    private fun solid(d: String, color: Int) = Layer(parse(d), color, 6f, true)
    private fun circle(x: Float, y: Float, r: Float, color: Int = Color.WHITE, fill: Boolean = false) =
        Layer(Path().apply { addCircle(x, y, r, Path.Direction.CW) }, color, 6f, fill)

    // Path data: absolute M L H V Q Z only, numbers separated by spaces.
    private fun parse(d: String): Path {
        val path = Path()
        val words = d.trim().split(' ')
        var i = 0
        var x = 0f
        var y = 0f
        fun next() = words[i++].toFloat()
        while (i < words.size) {
            when (words[i++]) {
                "M" -> { x = next(); y = next(); path.moveTo(x, y) }
                "L" -> { x = next(); y = next(); path.lineTo(x, y) }
                "H" -> { x = next(); path.lineTo(x, y) }
                "V" -> { y = next(); path.lineTo(x, y) }
                "Q" -> { val ax = next(); val ay = next(); x = next(); y = next(); path.quadTo(ax, ay, x, y) }
                "Z" -> path.close()
            }
        }
        return path
    }

    private val tuck = listOf(
        line("M -44 14 Q -46 -30 0 -34 Q 38 -34 46 -4 L 40 22 H 4 L -6 8 H -26 Z"),
        line("M -6 8 Q 0 -10 44 -10"),
        line("M -58 34 H 20 M -40 48 H 34", blue),
    )
    private val throttle = listOf(
        line("M -37 -6 L -30 -22 L 34 -31 L 41 -18 L 44 0 L 37 14 L -26 25 L -34 12 Z"),
        line("M -19 -20 L -12 20 M -4 -22 L 3 18 M 11 -24 L 18 15 M 38 -33 L 50 18 M -35 4 L -57 8"),
        line("M -30 -36 Q 2 -60 34 -44 M 34 -44 L 17 -46 M 34 -44 L 28 -59", amber),
    )
    private val disc = listOf(
        circle(0f, 0f, 44f), circle(0f, 0f, 17f),
        circle(0f, -31f, 4f, fill = true), circle(-27f, -15f, 4f, fill = true), circle(-27f, 16f, 4f, fill = true),
        circle(0f, 31f, 4f, fill = true), circle(27f, 16f, 4f, fill = true),
        solid("M 16 -52 Q 52 -42 56 -4 L 34 2 Q 30 -22 8 -32 Z", red),
    )
    private val rear = listOf(
        line("M -50 -16 L 14 4 L 48 2 Q 58 14 46 22 L 8 22 L -54 4"),
        circle(-50f, -6f, 10f),
        line("M 20 -34 V -12 M 20 -12 L 10 -23 M 20 -12 L 30 -23", red),
    )
    private val gearUp = listOf(line("M 0 28 V -30 M 0 -30 L -24 -6 M 0 -30 L 24 -6 M -26 46 H 26"))
    private val gearDown = listOf(line("M 0 -28 V 30 M 0 30 L -24 6 M 0 30 L 24 6 M -26 -46 H 26"))
    private val camera = listOf(line("M -40 -18 H -22 L -12 -34 H 12 L 22 -18 H 40 V 30 H -40 Z"), circle(0f, 5f, 15f))
    private val mirror = listOf(line("M -42 -26 Q 0 -42 42 -26 L 34 6 Q 0 18 -34 6 Z"), line("M 4 12 L -6 46 M -20 46 H 8 M -20 -14 L -8 -22"))
    private val pause = listOf(line("M -13 -24 V 24 M 13 -24 V 24"))
    private val rewind = listOf(line("M -2 -24 L -30 0 L -2 24 M 28 -24 L 0 0 L 28 24"))
    private val helmetIcon = listOf(line("M -44 14 Q -46 -30 0 -34 Q 38 -34 46 -4 L 40 22 H 4 L -6 8 H -26 Z"))
    private val padIcon = listOf(line("M -30 -10 V 14 M -42 2 H -18"), circle(22f, -8f, 7f), circle(34f, 10f, 7f))

    private val leanForward = listOf(circle(0f, -30f, 12f), line("M 0 40 V -8 M 0 -8 L -20 14 M 0 -8 L 20 14", blue))
    private val leanBack = listOf(circle(0f, 32f, 12f), line("M 0 -40 V 8 M 0 8 L -20 -14 M 0 8 L 20 -14", amber))

    private val arrow = parse("M -90 -82 H 30 Q 48 -82 62 -66 L 108 -12 Q 116 0 108 12 L 62 66 Q 48 82 30 82 H -90 Q -108 82 -108 64 V -64 Q -108 -82 -90 -82 Z")
    private val chevron = parse("M -20 -34 L 24 0 L -20 34")

    private val left = -1
    private val middle = 0
    private val right = 1

    private val keys = listOf(
        Key("left", 215f, 960f, 90f, left, emptyList(), 1f, steer = -1f),
        Key("right", 445f, 960f, 90f, left, emptyList(), 1f, steer = 1f),
        Key("back_w", 215f, 780f, 65f, left, emptyList(), 1f, lean = -1f, label = "WEIGHT BACK"),
        Key("fwd_w", 445f, 780f, 65f, left, emptyList(), 1f, lean = 1f, label = "WEIGHT FWD"),
        Key("tuck", 330f, 625f, 65f, left, emptyList(), 1f, bits = NativeBridge.Y, label = "TUCK"),
        Key("gas", 2550f, 875f, 105f, right, throttle, 1.2f, rt = 255, ring = amber),
        Key("brake", 2315f, 895f, 90f, right, disc, 1.05f, lt = 255, ring = red),
        Key("rear", 2110f, 905f, 65f, right, emptyList(), 1f, bits = NativeBridge.A, label = "REAR BRAKE"),
        Key("up", 2590f, 660f, 65f, right, emptyList(), 1f, bits = NativeBridge.B, label = "GEAR UP"),
        Key("down", 2430f, 660f, 65f, right, emptyList(), 1f, bits = NativeBridge.X, label = "GEAR DOWN"),
        Key("pause", 700f, 75f, 48f, middle, pause, 0.8f, bits = NativeBridge.START),
        Key("camera", 820f, 75f, 48f, middle, camera, 0.62f, bits = NativeBridge.BACK),
        Key("mirror", 940f, 75f, 48f, middle, mirror, 0.62f, bits = NativeBridge.R3),
        Key("rewind", 1060f, 75f, 48f, middle, rewind, 0.62f, bits = NativeBridge.LB),
    )
    private val toggle = Key("toggle", 1770f, 75f, 52f, middle, emptyList(), 1f)

    private val store by lazy { view.context.getSharedPreferences("race_pad2", Context.MODE_PRIVATE) }
    private var opacity = 1f
    private var loaded = false
    private var selected: Key? = null
    private var dragging = false
    private var grabX = 0f
    private var grabY = 0f

    private fun load() {
        if (loaded) return
        loaded = true
        opacity = store.getFloat("opacity", 1f)
        for (k in keys) {
            k.x = store.getFloat("x_" + k.id, k.homeX)
            k.y = store.getFloat("y_" + k.id, k.homeY)
            k.size = store.getFloat("s_" + k.id, 1f)
        }
    }

    private fun save() {
        val edit = store.edit().putFloat("opacity", opacity)
        for (k in keys) edit.putFloat("x_" + k.id, k.x).putFloat("y_" + k.id, k.y).putFloat("s_" + k.id, k.size)
        edit.apply()
    }

    private fun reset() {
        opacity = 1f
        for (k in keys) { k.x = k.homeX; k.y = k.homeY; k.size = 1f }
    }

    // Editor buttons, centred on the screen: x offset, y, half width, label.
    private class Tool(val dx: Float, val y: Float, val half: Float, val label: String)
    private val tools = listOf(
        Tool(-150f, 330f, 130f, "UKURAN -"), Tool(150f, 330f, 130f, "UKURAN +"),
        Tool(-150f, 450f, 130f, "TRANSPARAN"), Tool(150f, 450f, 130f, "JELAS"),
        Tool(0f, 570f, 130f, "RESET"),
    )

    private fun toolAt(x: Float, y: Float): Tool? = tools.firstOrNull {
        abs(x - (view.width / 2f + it.dx * unit())) <= it.half * unit() && abs(y - it.y * unit()) <= 48f * unit()
    }

    fun edit(event: MotionEvent): Boolean {
        load()
        val x = event.x
        val y = event.y
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                val tool = toolAt(x, y)
                if (tool != null) {
                    haptic()
                    val key = selected
                    when (tool.label) {
                        "UKURAN -" -> if (key != null) key.size = (key.size - 0.1f).coerceIn(0.6f, 1.8f)
                        "UKURAN +" -> if (key != null) key.size = (key.size + 0.1f).coerceIn(0.6f, 1.8f)
                        "TRANSPARAN" -> opacity = (opacity - 0.1f).coerceIn(0.3f, 1f)
                        "JELAS" -> opacity = (opacity + 0.1f).coerceIn(0.3f, 1f)
                        "RESET" -> reset()
                    }
                    save()
                } else {
                    selected = keys.lastOrNull { hit(it, x, y) }
                    val key = selected
                    if (key != null) {
                        dragging = true
                        grabX = x - cx(key)
                        grabY = y - cy(key)
                    }
                }
            }
            MotionEvent.ACTION_MOVE -> {
                val key = selected
                if (dragging && key != null) place(key, x - grabX, y - grabY)
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                if (dragging) save()
                dragging = false
            }
        }
        view.invalidate()
        return true
    }

    private fun place(k: Key, px: Float, py: Float) {
        val u = unit()
        if (u <= 0f) return
        val x = px.coerceIn(0f, view.width.toFloat())
        val y = py.coerceIn(0f, view.height.toFloat())
        k.x = when (k.anchor) {
            -1 -> x / u
            1 -> 2712f - (view.width - x) / u
            else -> 1356f + (x - view.width / 2f) / u
        }
        k.y = y / u
    }

    private val claims = HashMap<Int, Key>()
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        strokeCap = Paint.Cap.ROUND
        strokeJoin = Paint.Join.ROUND
    }

    private fun unit() = view.height / 1220f
    private fun cx(k: Key) = when (k.anchor) {
        -1 -> k.x * unit()
        1 -> view.width - (2712f - k.x) * unit()
        else -> view.width / 2f + (k.x - 1356f) * unit()
    }
    private fun cy(k: Key) = k.y * unit()

    private fun hit(k: Key, x: Float, y: Float): Boolean =
        if (k.steer != 0f) abs(x - cx(k)) <= k.r * 1.2f * unit() * k.size && abs(y - cy(k)) <= k.r * 1.15f * unit() * k.size
        else hypot(x - cx(k), y - cy(k)) <= k.r * unit() * k.size * 1.12f

    fun clear() = claims.clear()

    fun toggleTouched(event: MotionEvent): Boolean {
        load()
        val down = event.actionMasked == MotionEvent.ACTION_DOWN || event.actionMasked == MotionEvent.ACTION_POINTER_DOWN
        if (!down) return false
        val i = event.actionIndex
        if (!hit(toggle, event.getX(i), event.getY(i))) return false
        haptic()
        return true
    }

    fun touch(event: MotionEvent): Boolean {
        val i = event.actionIndex
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                val key = keys.firstOrNull { hit(it, event.getX(i), event.getY(i)) } ?: return true
                claims[event.getPointerId(i)] = key
                haptic()
            }
            MotionEvent.ACTION_MOVE -> {
                // A thumb may slide from one steering arrow to the other.
                var changed = false
                for (p in 0 until event.pointerCount) {
                    val id = event.getPointerId(p)
                    val now = claims[id] ?: continue
                    if (now.steer == 0f) continue
                    val other = keys.firstOrNull { it.steer != 0f && it !== now && hit(it, event.getX(p), event.getY(p)) } ?: continue
                    claims[id] = other
                    haptic()
                    changed = true
                }
                if (!changed) return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> {
                if (claims.remove(event.getPointerId(i)) == null) return true
            }
            MotionEvent.ACTION_CANCEL -> claims.clear()
            else -> return true
        }
        push()
        view.invalidate()
        return true
    }

    private fun push() {
        var bits = 0
        var lt = 0
        var rt = 0
        var x = 0f
        var y = 0f
        for (k in claims.values.toSet()) {
            bits = bits or k.bits
            lt = maxOf(lt, k.lt)
            rt = maxOf(rt, k.rt)
            x += k.steer
            y += k.lean
        }
        if (Macro.playing || !NativeBridge.isLoaded()) return
        val lx = x.coerceIn(-1f, 1f)
        val ly = y.coerceIn(-1f, 1f)
        Macro.record(Macro.TOUCH, bits, lt, rt, lx, ly, 0f, 0f)
        NativeBridge.nativeTouchState(bits, lt, rt, lx, ly, 0f, 0f)
    }

    private fun tint(color: Int, alpha: Int) =
        Color.argb((alpha * opacity).toInt(), Color.red(color), Color.green(color), Color.blue(color))

    private fun drawLayers(canvas: Canvas, layers: List<Layer>) {
        for (layer in layers) {
            paint.style = if (layer.fill) Paint.Style.FILL else Paint.Style.STROKE
            paint.strokeWidth = layer.width
            paint.color = tint(layer.color, 225)
            canvas.drawPath(layer.path, paint)
        }
    }

    private fun drawKey(canvas: Canvas, k: Key, icon: List<Layer>, pressed: Boolean) {
        canvas.save()
        canvas.translate(cx(k), cy(k))
        canvas.scale(unit() * k.size, unit() * k.size)
        if (k.steer != 0f) {
            canvas.scale(k.steer * k.r / 112f, k.r / 112f)
            paint.style = Paint.Style.FILL
            paint.color = if (pressed) tint(Color.WHITE, 90) else tint(Color.BLACK, 56)
            canvas.drawPath(arrow, paint)
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = 5f
            paint.color = tint(Color.WHITE, 185)
            canvas.drawPath(arrow, paint)
            paint.strokeWidth = 14f
            paint.color = tint(Color.WHITE, 230)
            canvas.drawPath(chevron, paint)
        } else {
            paint.style = Paint.Style.FILL
            paint.color = if (pressed) tint(Color.WHITE, 90) else tint(Color.BLACK, 51)
            canvas.drawCircle(0f, 0f, k.r, paint)
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = 5f
            paint.color = tint(k.ring, 185)
            paint.pathEffect = DashPathEffect(floatArrayOf(k.r * 1.75f, k.r * 0.344f), 0f)
            canvas.save()
            canvas.rotate(-20f)
            canvas.drawCircle(0f, 0f, k.r, paint)
            canvas.restore()
            paint.pathEffect = null
            if (k.label.isNotEmpty()) drawLabel(canvas, k.label, k.r)
            else { canvas.scale(k.scale, k.scale); drawLayers(canvas, icon) }
        }
        canvas.restore()
    }

    private fun drawLabel(canvas: Canvas, label: String, r: Float) {
        val words = label.split(' ')
        paint.style = Paint.Style.FILL
        paint.color = tint(Color.WHITE, 235)
        paint.textSize = r * 0.38f
        paint.textAlign = Paint.Align.CENTER
        paint.isFakeBoldText = true
        var y = r * 0.14f - (words.size - 1) * r * 0.22f
        for (w in words) { canvas.drawText(w, 0f, y, paint); y += r * 0.44f }
        paint.isFakeBoldText = false
    }

    fun draw(canvas: Canvas, editing: Boolean) {
        load()
        for (k in keys) drawKey(canvas, k, k.icon, claims.containsValue(k) || (editing && k === selected))
        drawToggle(canvas)
        if (!editing) return
        val u = unit()
        for (tool in tools) {
            val x = view.width / 2f + tool.dx * u
            val y = tool.y * u
            paint.style = Paint.Style.FILL
            paint.color = Color.argb(215, 20, 24, 34)
            canvas.drawRoundRect(x - tool.half * u, y - 48f * u, x + tool.half * u, y + 48f * u, 20f * u, 20f * u, paint)
            paint.color = Color.WHITE
            paint.textSize = 36f * u
            paint.textAlign = Paint.Align.CENTER
            canvas.drawText(tool.label, x, y + 13f * u, paint)
        }
    }

    /** Race mode shows a pad (back to menus); menu mode shows a helmet (into the race). */
    fun drawToggle(canvas: Canvas) {
        load()
        toggle.label = "SWITCH PAD"
        drawKey(canvas, toggle, emptyList(), false)
    }
}