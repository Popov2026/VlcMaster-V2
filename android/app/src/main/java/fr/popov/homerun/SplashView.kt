package fr.popov.homerun

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.graphics.Typeface
import android.os.SystemClock
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup

/**
 * Animation de lancement (2 s) au-dessus de tout l'écran principal, puis fondu.
 *
 * Même déroulé que sous Windows, Linux et macOS (temps en secondes) :
 *   0    – 0,45 : le téléviseur apparaît en rebondissant (échelle 0,7 → 1) ;
 *   0,15 – 0,65 : les antennes oscillent (−12° → +6° → 0°) ;
 *   0,3  – 0,65 : l'écran s'allume comme un vieux téléviseur (point blanc → ligne → écran bleu) ;
 *   0,6  – 0,9  : le triangle « lecture » glisse en place ;
 *   0,8  – 1,05 : le point rouge d'enregistrement apparaît ;
 *   0,85 / 1,0  : le nom puis la version montent en fondu ;
 *   1,5  – 2    : tout disparaît en fondu et laisse voir l'appli.
 * Ne prend pas le focus (télécommande) ; un appui la ferme.  Coordonnées de l'icône : 0..108, comme ic_launcher.
 */
class SplashView(ctx: Context) : View(ctx) {
    private var t0 = 0L
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val path = Path()
    private val rect = RectF()
    private val dp = resources.displayMetrics.density
    private val version = BuildConfig.VERSION_NAME

    init {
        isFocusable = false
        isClickable = true
    }

    companion object {
        /** Pose l'animation sur tout le conteneur (premier lancement de l'activité seulement). */
        fun show(root: ViewGroup) {
            val s = SplashView(root.context)
            root.addView(s, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
            root.post { s.bringToFront() }
        }

        private fun clamp(x: Float) = x.coerceIn(0f, 1f)
        private fun seg(t: Float, a: Float, d: Float) = clamp((t - a) / d)
        private fun out(x: Float): Float { val y = 1 - x; return 1 - y * y * y }
        private fun back(x: Float): Float { val c1 = 1.70158f * 1.3f; val c3 = c1 + 1; val y = x - 1; return 1 + c3 * y * y * y + c1 * y * y }
        private fun argb(c: Int, a: Float) = Color.argb((255 * clamp(a)).toInt(), (c shr 16) and 255, (c shr 8) and 255, c and 255)
    }

    private fun finish() {
        (parent as? ViewGroup)?.removeView(this)
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (event.action == MotionEvent.ACTION_DOWN) finish()
        return true
    }

    override fun onDraw(canvas: Canvas) {
        val now = SystemClock.uptimeMillis()
        if (t0 == 0L) t0 = now
        val t = (now - t0) / 1000f
        if (t >= 2f) { post { finish() }; return }
        alpha = if (t < 1.5f) 1f else 1 - (t - 1.5f) / 0.5f
        canvas.drawColor(0xFF14181C.toInt())
        val b = 150 * dp; val th = 24 * dp; val vh = 13 * dp
        val total = b + 10 * dp + th * 4 / 3 + 2 * dp + vh * 4 / 3
        val ix = (width - b) / 2; val iy = (height - total) / 2
        canvas.save()
        canvas.translate(ix, iy)
        canvas.scale(b / 108, b / 108)
        drawIcon(canvas, t)
        canvas.restore()
        val y = iy + b + 10 * dp
        drawText(canvas, "HomeRun Player", th, true, 0xFFFFFF, seg(t, 0.85f, 0.35f), y)
        drawText(canvas, "v$version", vh, false, 0x8A96A3, seg(t, 1.0f, 0.35f), y + th * 4 / 3 + 2 * dp)
        postInvalidateOnAnimation()
    }

    private fun drawIcon(c: Canvas, t: Float) {
        val p = seg(t, 0f, 0.45f); val k = 0.7f + 0.3f * back(p); val op = out(p)
        c.scale(k, k, 54f, 54f)
        c.saveLayerAlpha(0f, 0f, 108f, 108f, (255 * op).toInt())
        paint.style = Paint.Style.FILL

        paint.color = argb(0x1E88E5, 1f)
        rect.set(14f, 14f, 94f, 94f); c.drawRoundRect(rect, 18f, 18f, paint)

        // antennes
        var e = out(seg(t, 0.15f, 0.5f))
        val rot: Float; val ao: Float
        if (e < 0.6f) { rot = -12 + 18 * e / 0.6f; ao = e / 0.6f } else { rot = 6 - 6 * (e - 0.6f) / 0.4f; ao = 1f }
        if (ao > 0) {
            c.save()
            c.rotate(rot, 54f, 38f)
            paint.color = argb(0xFFFFFF, ao)
            paint.style = Paint.Style.STROKE; paint.strokeWidth = 3f; paint.strokeCap = Paint.Cap.ROUND
            c.drawLine(46f, 36f, 38f, 26f, paint)
            c.drawLine(62f, 36f, 70f, 26f, paint)
            paint.style = Paint.Style.FILL
            c.drawCircle(38f, 26f, 3f, paint)
            c.drawCircle(70f, 26f, 3f, paint)
            c.restore()
        }

        // cadre blanc
        paint.color = Color.WHITE
        rect.set(26f, 38f, 82f, 74f); c.drawRoundRect(rect, 4f, 4f, paint)

        // écran qui s'allume : point blanc → ligne → écran bleu
        e = out(seg(t, 0.3f, 0.35f))
        val sx: Float; val sy: Float; val mix: Float
        if (e < 0.5f) { sx = 0.05f + 0.95f * e / 0.5f; sy = 0.02f + 0.02f * e / 0.5f; mix = 0f }
        else { sx = 1f; sy = 0.04f + 0.96f * (e - 0.5f) / 0.5f; mix = (e - 0.5f) / 0.5f }
        c.save()
        c.scale(sx, sy, 54f, 55f)
        paint.color = Color.rgb((255 + (0x1E - 255) * mix).toInt(), (255 + (0x88 - 255) * mix).toInt(), (255 + (0xE5 - 255) * mix).toInt())
        c.drawRect(33f, 42f, 75f, 68f, paint)
        c.restore()

        // triangle « lecture »
        e = out(seg(t, 0.6f, 0.3f))
        if (e > 0) {
            val dx = -8 * (1 - e)
            paint.color = argb(0x64B5F6, e)
            path.reset()
            path.moveTo(48 + dx, 47f); path.lineTo(62 + dx, 55f); path.lineTo(48 + dx, 63f); path.close()
            c.drawPath(path, paint)
        }

        // point rouge
        e = out(seg(t, 0.8f, 0.25f))
        if (e > 0) {
            val s = if (e < 0.7f) 1.5f * e / 0.7f else 1.5f - 0.5f * (e - 0.7f) / 0.3f
            paint.color = argb(0xE53935, if (e < 0.7f) e / 0.7f else 1f)
            c.drawCircle(72f, 46f, 2.6f * s, paint)
        }
        c.restore()
    }

    private fun drawText(c: Canvas, s: String, size: Float, bold: Boolean, color: Int, p: Float, y: Float) {
        val e = out(p)
        if (e <= 0) return
        paint.style = Paint.Style.FILL
        paint.textSize = size
        paint.typeface = if (bold) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        paint.textAlign = Paint.Align.CENTER
        paint.color = argb(color, e)
        c.drawText(s, width / 2f, y + 8 * dp * (1 - e) - paint.ascent(), paint)
        paint.textAlign = Paint.Align.LEFT
    }
}
