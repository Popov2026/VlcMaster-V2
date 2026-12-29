package fr.popov.homerun

/**
 * Décodeur AC-4 de l'appareil, souvent unique, demandé par deux images : image principale (0) et seconde image (1).
 * Un échec fait passer l'image à ffmpeg ; il n'est définitif (jusqu'à la fermeture du processus) que si le décodeur
 * n'a jamais rien donné, seul.  Sinon il est oublié quand la seconde image se ferme ou qu'on quitte l'appli.
 *
 * Aucune dépendance à Android : testé sur l'ordinateur (HwPolicyTest).
 */
class HwPolicy {
    /** Une utilisation du décodeur ; [current] = faux dès que la chaîne a changé (il va être rendu). */
    class Use(val pic: Int, val current: () -> Boolean)

    private val lock = Object()
    private val uses = ArrayList<Use>()
    private val bad = BooleanArray(2)
    private val temp = BooleanArray(2)
    private var worked = false
    private var single = false                  // la seconde image a pris le décodeur de la principale : plus jamais

    fun ready(pic: Int) = synchronized(lock) { !bad[0] && !bad[pic] && !(pic == 1 && single) }

    /** Avant d'ouvrir le décodeur : attend ([ms] au plus) que la chaîne précédente l'ait rendu. */
    fun enter(pic: Int, ms: Long, current: () -> Boolean): Use = synchronized(lock) {
        val end = System.nanoTime() + ms * 1_000_000
        while (uses.any { !it.current() }) {
            val left = (end - System.nanoTime()) / 1_000_000
            if (left <= 0) break
            lock.wait(minOf(left, 100))
        }
        Use(pic, current).also { uses += it }
    }

    fun leave(u: Use) = synchronized(lock) { uses.remove(u); lock.notifyAll() }

    /** Premier son décodé. */
    fun works() = synchronized(lock) { worked = true }

    /** Échec du décodeur pour l'utilisation [u] ; à appeler avant [leave].  Vrai s'il sera oublié. */
    fun failed(u: Use): Boolean = synchronized(lock) {
        val shared = uses.any { it !== u }
        bad[u.pic] = true
        temp[u.pic] = worked || shared
        if (u.pic == 0 && uses.any { it.pic == 1 }) single = true
        temp[u.pic]
    }

    /** Seconde image fermée : vrai si l'image principale peut reprendre le décodeur. */
    fun pipClosed(): Boolean = synchronized(lock) {
        val back = bad[0] && temp[0]
        if (back) bad[0] = false
        back
    }

    /** Appli quittée : les échecs passagers sont oubliés. */
    fun left() = synchronized(lock) { for (i in 0..1) if (temp[i]) bad[i] = false }

    fun reset() = synchronized(lock) { bad.fill(false); worked = false; single = false }
}
