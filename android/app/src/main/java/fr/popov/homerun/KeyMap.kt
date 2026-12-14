package fr.popov.homerun

import android.app.Activity
import android.app.Dialog
import android.content.Context
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.InputDevice
import android.view.KeyEvent
import android.view.LayoutInflater
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.LinearLayout
import android.widget.TextView
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView

/** Actions que l'on peut donner à une touche ou à un bouton.   (↔ src/keymap.h) */
enum class KeyAction(val label: Int) {
    NONE(R.string.km_act_none), OK(R.string.km_act_ok), CHUP(R.string.km_act_chup), CHDOWN(R.string.km_act_chdown),
    LAST(R.string.km_act_last), VOLUP(R.string.km_act_volup), VOLDOWN(R.string.km_act_voldown), MUTE(R.string.km_act_mute),
    PAUSE(R.string.km_act_pause), STOP(R.string.km_act_stop), LIVE(R.string.km_act_live), GUIDE(R.string.km_act_guide), RECS(R.string.km_act_recs),
    RECORD(R.string.km_act_record), INFO(R.string.km_act_info), PIP(R.string.km_act_pip), SWAP(R.string.km_act_swap),
    SIDE(R.string.km_act_side), AUDIO(R.string.km_act_audio), SUBS(R.string.km_act_subs), LIST(R.string.km_act_list), SETTINGS(R.string.km_act_settings);
    val repeats get() = this == VOLUP || this == VOLDOWN
}

/**
 * Rôle des touches et des boutons pendant qu'on regarde une chaîne.  Identifiant : le code Android de la touche, ou
 * moins son code matériel si Android ne la connaît pas.  Les rôles d'origine sont dans MainActivity.handleKey ; DEF les
 * répète pour l'affichage.  Seules les différences choisies par l'utilisateur sont gardées et passent avant le reste.
 */
object KeyMap {
    private val DEF = linkedMapOf(
        KeyEvent.KEYCODE_BUTTON_A to KeyAction.PAUSE, KeyEvent.KEYCODE_BUTTON_X to KeyAction.RECORD, KeyEvent.KEYCODE_BUTTON_Y to KeyAction.GUIDE,
        KeyEvent.KEYCODE_BUTTON_L1 to KeyAction.CHDOWN, KeyEvent.KEYCODE_BUTTON_R1 to KeyAction.CHUP,
        KeyEvent.KEYCODE_BUTTON_L2 to KeyAction.PIP, KeyEvent.KEYCODE_BUTTON_R2 to KeyAction.AUDIO,
        KeyEvent.KEYCODE_BUTTON_START to KeyAction.OK, KeyEvent.KEYCODE_BUTTON_SELECT to KeyAction.INFO,
        KeyEvent.KEYCODE_BUTTON_THUMBL to KeyAction.MUTE, KeyEvent.KEYCODE_BUTTON_THUMBR to KeyAction.LIST,
        KeyEvent.KEYCODE_DPAD_LEFT to KeyAction.OK, KeyEvent.KEYCODE_DPAD_UP to KeyAction.CHUP, KeyEvent.KEYCODE_DPAD_DOWN to KeyAction.CHDOWN,
        KeyEvent.KEYCODE_DPAD_RIGHT to KeyAction.INFO, KeyEvent.KEYCODE_DPAD_CENTER to KeyAction.LIST, KeyEvent.KEYCODE_ENTER to KeyAction.LIST,
        KeyEvent.KEYCODE_MENU to KeyAction.LIST, KeyEvent.KEYCODE_F to KeyAction.LIST,
        KeyEvent.KEYCODE_CHANNEL_UP to KeyAction.CHUP, KeyEvent.KEYCODE_PAGE_UP to KeyAction.CHUP, KeyEvent.KEYCODE_MEDIA_NEXT to KeyAction.CHUP,
        KeyEvent.KEYCODE_CHANNEL_DOWN to KeyAction.CHDOWN, KeyEvent.KEYCODE_PAGE_DOWN to KeyAction.CHDOWN, KeyEvent.KEYCODE_MEDIA_PREVIOUS to KeyAction.CHDOWN,
        KeyEvent.KEYCODE_LAST_CHANNEL to KeyAction.LAST, KeyEvent.KEYCODE_DEL to KeyAction.LAST,
        KeyEvent.KEYCODE_MEDIA_STOP to KeyAction.STOP, KeyEvent.KEYCODE_X to KeyAction.STOP, KeyEvent.KEYCODE_H to KeyAction.LIST, KeyEvent.KEYCODE_M to KeyAction.MUTE,
        KeyEvent.KEYCODE_VOLUME_UP to KeyAction.VOLUP, KeyEvent.KEYCODE_VOLUME_DOWN to KeyAction.VOLDOWN, KeyEvent.KEYCODE_VOLUME_MUTE to KeyAction.MUTE,
        KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE to KeyAction.PAUSE, KeyEvent.KEYCODE_MEDIA_PAUSE to KeyAction.PAUSE, KeyEvent.KEYCODE_MEDIA_PLAY to KeyAction.PAUSE,
        KeyEvent.KEYCODE_D to KeyAction.LIVE, KeyEvent.KEYCODE_GUIDE to KeyAction.GUIDE, KeyEvent.KEYCODE_G to KeyAction.GUIDE, KeyEvent.KEYCODE_PROG_BLUE to KeyAction.GUIDE,
        KeyEvent.KEYCODE_E to KeyAction.RECS,
        KeyEvent.KEYCODE_MEDIA_RECORD to KeyAction.RECORD, KeyEvent.KEYCODE_R to KeyAction.RECORD, KeyEvent.KEYCODE_PROG_RED to KeyAction.RECORD,
        KeyEvent.KEYCODE_I to KeyAction.INFO, KeyEvent.KEYCODE_INFO to KeyAction.INFO,
        KeyEvent.KEYCODE_P to KeyAction.PIP, KeyEvent.KEYCODE_PROG_GREEN to KeyAction.PIP, KeyEvent.KEYCODE_J to KeyAction.SIDE,
        KeyEvent.KEYCODE_MEDIA_AUDIO_TRACK to KeyAction.AUDIO, KeyEvent.KEYCODE_V to KeyAction.AUDIO, KeyEvent.KEYCODE_L to KeyAction.AUDIO, KeyEvent.KEYCODE_PROG_YELLOW to KeyAction.AUDIO,
        KeyEvent.KEYCODE_CAPTIONS to KeyAction.SUBS, KeyEvent.KEYCODE_U to KeyAction.SUBS,
        KeyEvent.KEYCODE_S to KeyAction.SETTINGS, KeyEvent.KEYCODE_SETTINGS to KeyAction.SETTINGS,
    )
    private var user: MutableMap<Int, KeyAction>? = null

    private fun map(ctx: Context): MutableMap<Int, KeyAction> = user ?: run {
        val m = mutableMapOf<Int, KeyAction>()
        for (s in Prefs.get(ctx).sp.getString("keymap", "")!!.split(';')) {
            val id = s.substringBefore('=').toIntOrNull() ?: continue
            m[id] = KeyAction.entries.find { it.name == s.substringAfter('=') } ?: continue
        }
        m.also { user = it }
    }

    private fun save(ctx: Context) =
        Prefs.get(ctx).sp.edit().putString("keymap", map(ctx).entries.joinToString(";") { "${it.key}=${it.value.name}" }).apply()

    fun id(e: KeyEvent): Int = if (e.keyCode != KeyEvent.KEYCODE_UNKNOWN) e.keyCode else -e.scanCode

    /** Rôle choisi par l'utilisateur, null si la touche garde celui d'origine. */
    fun user(ctx: Context, id: Int): KeyAction? = map(ctx)[id]
    fun action(ctx: Context, id: Int): KeyAction = map(ctx)[id] ?: DEF[id] ?: KeyAction.NONE
    fun changed(ctx: Context) = map(ctx).isNotEmpty()

    fun set(ctx: Context, id: Int, a: KeyAction) {
        if (a == (DEF[id] ?: KeyAction.NONE)) map(ctx).remove(id) else map(ctx)[id] = a
        save(ctx)
    }

    fun clear(ctx: Context, a: KeyAction) {
        for (id in ids(ctx, a)) if (DEF.containsKey(id)) map(ctx)[id] = KeyAction.NONE else map(ctx).remove(id)
        save(ctx)
    }

    fun reset(ctx: Context) { map(ctx).clear(); save(ctx) }

    fun ids(ctx: Context, a: KeyAction): List<Int> =
        (DEF.filter { it.value == a && it.key !in map(ctx) }.keys + map(ctx).filter { it.value == a }.keys).toList()

    fun isPad(id: Int) = KeyEvent.isGamepadButton(id)
    fun isDigit(id: Int) = id in KeyEvent.KEYCODE_0..KeyEvent.KEYCODE_9 || id in KeyEvent.KEYCODE_NUMPAD_0..KeyEvent.KEYCODE_NUMPAD_9

    fun name(ctx: Context, id: Int): String = when (id) {
        KeyEvent.KEYCODE_BUTTON_A -> "A / ✕"; KeyEvent.KEYCODE_BUTTON_B -> "B / ○"
        KeyEvent.KEYCODE_BUTTON_X -> "X / □"; KeyEvent.KEYCODE_BUTTON_Y -> "Y / △"
        KeyEvent.KEYCODE_BUTTON_L1 -> "LB / L1"; KeyEvent.KEYCODE_BUTTON_R1 -> "RB / R1"
        KeyEvent.KEYCODE_BUTTON_L2 -> "LT / L2"; KeyEvent.KEYCODE_BUTTON_R2 -> "RT / R2"
        KeyEvent.KEYCODE_BUTTON_THUMBL -> "L3"; KeyEvent.KEYCODE_BUTTON_THUMBR -> "R3"
        KeyEvent.KEYCODE_BUTTON_START -> "Start / Options"; KeyEvent.KEYCODE_BUTTON_SELECT -> "Back / Share"
        KeyEvent.KEYCODE_DPAD_UP -> "↑"; KeyEvent.KEYCODE_DPAD_DOWN -> "↓"; KeyEvent.KEYCODE_DPAD_LEFT -> "←"; KeyEvent.KEYCODE_DPAD_RIGHT -> "→"
        KeyEvent.KEYCODE_DPAD_CENTER -> "OK"
        KeyEvent.KEYCODE_PROG_RED -> ctx.getString(R.string.km_red); KeyEvent.KEYCODE_PROG_GREEN -> ctx.getString(R.string.km_green)
        KeyEvent.KEYCODE_PROG_YELLOW -> ctx.getString(R.string.km_yellow); KeyEvent.KEYCODE_PROG_BLUE -> ctx.getString(R.string.km_blue)
        else -> if (id <= 0) "${ctx.getString(R.string.km_key)} ${-id}"
            else KeyEvent.keyCodeToString(id).removePrefix("KEYCODE_").removePrefix("MEDIA_").replace('_', ' ')
                .let { if (it.length > 1) it.take(1) + it.drop(1).lowercase() else it }
    }
}

/** Gâchettes des manettes qui n'envoient qu'un axe : transforme leur mouvement en touches L2 / R2. */
class TriggerKeys(private val press: (KeyEvent) -> Unit) {
    private var down = 0
    fun onMotion(ev: MotionEvent) {
        if (!ev.isFromSource(InputDevice.SOURCE_JOYSTICK) || ev.action != MotionEvent.ACTION_MOVE ||
            ev.device?.hasKeys(KeyEvent.KEYCODE_BUTTON_L2)?.get(0) != false) return
        val now = (if (maxOf(ev.getAxisValue(MotionEvent.AXIS_LTRIGGER), ev.getAxisValue(MotionEvent.AXIS_BRAKE)) > 0.4f) 1 else 0) or
            (if (maxOf(ev.getAxisValue(MotionEvent.AXIS_RTRIGGER), ev.getAxisValue(MotionEvent.AXIS_GAS)) > 0.4f) 2 else 0)
        val new = now and down.inv()
        down = now
        if (new and 1 != 0) press(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_BUTTON_L2))
        if (new and 2 != 0) press(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_BUTTON_R2))
    }
}

/** Reçoit toutes les touches, sans les exécuter ; se ferme seule après quelques secondes sans appui. */
private class KeyDialog(ctx: Activity, text: String, private val seconds: Int, private val onKey: (KeyDialog, Int) -> Unit,
                        private val onTimeout: () -> Unit = {}) : Dialog(ctx) {
    val label = TextView(ctx).apply {
        this.text = text
        textSize = 20f
        gravity = Gravity.CENTER
        val p = (28 * resources.displayMetrics.density).toInt()
        setPadding(p, p, p, p)
    }
    private val h = Handler(Looper.getMainLooper())
    private val end = Runnable { if (isShowing) { dismiss(); onTimeout() } }
    private val triggers = TriggerKeys { dispatchKeyEvent(it) }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        label.isFocusable = true
        setContentView(label)
        label.requestFocus()
        window?.setLayout((context.resources.displayMetrics.widthPixels * 0.8).toInt(), ViewGroup.LayoutParams.WRAP_CONTENT)
        setOnDismissListener { h.removeCallbacks(end) }
    }

    override fun onStart() { super.onStart(); rearm() }
    private fun rearm() { h.removeCallbacks(end); h.postDelayed(end, seconds * 1000L) }

    override fun dispatchKeyEvent(e: KeyEvent): Boolean {
        if (e.action == KeyEvent.ACTION_DOWN && e.repeatCount == 0) { rearm(); onKey(this, KeyMap.id(e)) }
        return true
    }

    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean { triggers.onMotion(ev); return super.dispatchGenericMotionEvent(ev) }
}

/** Paramètres › Manette / télécommande : essai des touches et affectation. */
class RemoteActivity : AppCompatActivity() {
    private val acts = KeyAction.entries.filter { it != KeyAction.NONE }
    private lateinit var info: TextView
    private val rows = Rows()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        title = getString(R.string.km_tab)
        val p = (16 * resources.displayMetrics.density).toInt()
        val root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        root.addView(TextView(this).apply { text = getString(R.string.km_help_tv); setPadding(p, p / 2, p, 0); alpha = 0.8f })
        info = TextView(this).apply { setPadding(p, p / 2, p, 0) }
        root.addView(info)
        val bar = LinearLayout(this).apply { setPadding(p / 2, 0, p / 2, 0) }
        bar.addView(Button(this).apply { text = getString(R.string.km_test_btn); setOnClickListener { test() } })
        bar.addView(Button(this).apply { text = getString(R.string.km_reset); setOnClickListener { reset() } })
        root.addView(bar)
        root.addView(RecyclerView(this).apply { layoutManager = LinearLayoutManager(this@RemoteActivity); adapter = rows },
            LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        setContentView(root)
    }

    override fun onResume() {
        super.onResume()
        val pad = InputDevice.getDeviceIds().map { InputDevice.getDevice(it) }
            .firstOrNull { it != null && it.sources and InputDevice.SOURCE_GAMEPAD == InputDevice.SOURCE_GAMEPAD }
        info.text = if (pad != null) getString(R.string.km_found, pad.name) else getString(R.string.km_nopad)
    }

    private fun test() = KeyDialog(this, getString(R.string.km_wait), 6, { d, id ->
        d.label.text = getString(R.string.km_got, KeyMap.name(this, id),
            getString(if (KeyMap.isDigit(id)) R.string.km_digit else KeyMap.action(this, id).label))
    }).show()

    private fun assign(a: KeyAction) = KeyDialog(this, getString(R.string.km_press, getString(a.label)), 8, { d, id ->
        d.dismiss()
        val n = KeyMap.name(this, id)
        if (id == KeyEvent.KEYCODE_BACK || id == KeyEvent.KEYCODE_ESCAPE) return@KeyDialog          // Retour annule
        if (KeyMap.isDigit(id)) { info.text = getString(R.string.km_digits); return@KeyDialog }
        val old = KeyMap.action(this, id)
        KeyMap.set(this, id, a)
        info.text = if (old != KeyAction.NONE && old != a) getString(R.string.km_before, n, getString(a.label), getString(old.label))
            else "$n : « ${getString(a.label)} »"
        rows.notifyItemRangeChanged(0, acts.size)
    }, { info.text = getString(R.string.km_timeout) }).show()

    private fun reset() {
        if (!KeyMap.changed(this)) return
        AlertDialog.Builder(this).setMessage(R.string.km_resetq)
            .setPositiveButton(R.string.km_reset) { _, _ -> KeyMap.reset(this); rows.notifyItemRangeChanged(0, acts.size) }
            .setNegativeButton(android.R.string.cancel, null).show()
    }

    private fun choose(a: KeyAction) {
        AlertDialog.Builder(this).setTitle(a.label)
            .setItems(arrayOf(getString(R.string.km_assign), getString(R.string.km_clear))) { _, w ->
                if (w == 0) assign(a) else { KeyMap.clear(this, a); rows.notifyItemRangeChanged(0, acts.size) }
            }.show()
    }

    private inner class Rows : RecyclerView.Adapter<RecyclerView.ViewHolder>() {
        override fun getItemCount() = acts.size
        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): RecyclerView.ViewHolder =
            object : RecyclerView.ViewHolder(LayoutInflater.from(parent.context).inflate(R.layout.item_two_lines, parent, false)) {}
        override fun onBindViewHolder(vh: RecyclerView.ViewHolder, pos: Int) {
            val a = acts[pos]
            val ctx = this@RemoteActivity
            val (pad, keys) = KeyMap.ids(ctx, a).partition { KeyMap.isPad(it) }
            vh.itemView.findViewById<TextView>(R.id.t1).text = getString(a.label)
            vh.itemView.findViewById<TextView>(R.id.t2).text = listOf(R.string.km_pad to pad, R.string.km_keys to keys)
                .filter { it.second.isNotEmpty() }
                .joinToString("   ·   ") { (t, l) -> getString(t) + " : " + l.joinToString(", ") { KeyMap.name(ctx, it) } }
                .ifEmpty { "—" }
            vh.itemView.setOnClickListener { choose(a) }
        }
    }
}

/** Liste des touches et des gestes : ⋮ › Raccourcis, F1, Paramètres.   (↔ ShowKeys) */
fun showKeysHelp(ctx: Context) {
    AlertDialog.Builder(ctx).setTitle(R.string.keys_title).setMessage(R.string.keys_help)
        .setPositiveButton(android.R.string.ok, null).show()
}
