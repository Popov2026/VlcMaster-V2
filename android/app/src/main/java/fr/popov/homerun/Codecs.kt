package fr.popov.homerun

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioTrack
import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaCodecList
import android.media.MediaFormat
import android.os.Build

/** Décodeurs de l'appareil : recherche, diagnostic pour le journal, décodage du son AC-4. */
object Codecs {
    const val AC4 = "audio/ac4"

    private val all: List<MediaCodecInfo> by lazy {
        runCatching { MediaCodecList(MediaCodecList.REGULAR_CODECS).codecInfos.filter { !it.isEncoder } }.getOrDefault(emptyList())
    }
    private fun of(mime: String) = all.filter { c -> c.supportedTypes.any { it.equals(mime, true) } }

    /** Décodeur AC-4 que l'appareil ouvre aux applis, ou null. */
    val ac4: String? by lazy { of(AC4).firstOrNull()?.name }

    /** Puce Amlogic (nombreux boîtiers TV) : son second décodeur vidéo donne souvent une image verte ou saccadée. */
    val amlogic: Boolean by lazy {
        val soc = if (Build.VERSION.SDK_INT >= 31) Build.SOC_MANUFACTURER else ""
        (listOf(soc, Build.HARDWARE, Build.BOARD) + all.map { it.name }).any { it.contains("amlogic", true) }
    }

    /** Ce que l'appareil annonce : pour le journal AC-4. */
    fun report(ctx: Context): String {
        val o = StringBuilder("appareil : ${Build.MANUFACTURER} ${Build.MODEL}, puce " +
            (if (Build.VERSION.SDK_INT >= 31) "${Build.SOC_MANUFACTURER} ${Build.SOC_MODEL}" else Build.HARDWARE) +
            if (amlogic) " (Amlogic)" else "")
        o.append("\n  décodeur AC-4 ouvert aux applis : ${ac4 ?: "AUCUN"}")
        o.append("\n  AC-4 envoyé tel quel à la sortie son : ${passthrough(ctx)}")
        for (mime in listOf("video/mpeg2", "video/avc", "video/hevc"))
            o.append("\n  $mime : " + of(mime).joinToString(", ") { c ->
                val max = if (Build.VERSION.SDK_INT >= 23)
                    runCatching { "×${c.getCapabilitiesForType(mime).maxSupportedInstances}" }.getOrDefault("") else ""
                c.name + " " + max }.ifEmpty { "(aucun)" })
        o.append("\n  décodeurs son : " + all.filter { c -> c.supportedTypes.any { it.startsWith("audio/", true) } }.joinToString(", ") { it.name })
        return o.toString()
    }

    private val movie by lazy { AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA)
        .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE).build() }

    @Suppress("DEPRECATION")
    private fun direct(mask: Int) = Build.VERSION.SDK_INT >= 29 && AudioTrack.isDirectPlaybackSupported(
        AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_AC4).setSampleRate(48000).setChannelMask(mask).build(), movie)

    /** La sortie audio (puce Dolby du boîtier, ou télé en HDMI) accepte-t-elle l'AC-4 non décodé ?  Option « AC-4 direct ». */
    fun directAc4(): Boolean = runCatching { direct(AudioFormat.CHANNEL_OUT_STEREO) || direct(AudioFormat.CHANNEL_OUT_5POINT1) }.getOrDefault(false)

    /** Le détail, pour le journal. */
    private fun passthrough(ctx: Context): String {
        if (Build.VERSION.SDK_INT < 28) return "inconnu (avant Android 9)"
        return runCatching {
            val am = ctx.getSystemService(Context.AUDIO_SERVICE) as AudioManager
            val dev = am.getDevices(AudioManager.GET_DEVICES_OUTPUTS).filter { AudioFormat.ENCODING_AC4 in it.encodings }
                .joinToString(", ") { "type ${it.type}" }.ifEmpty { "non annoncé" }
            val direct = if (Build.VERSION.SDK_INT >= 29) {
                listOf("stéréo" to AudioFormat.CHANNEL_OUT_STEREO, "5.1" to AudioFormat.CHANNEL_OUT_5POINT1).joinToString(", ") { (n, m) ->
                    "$n ${if (direct(m)) "OUI" else "non"}"
                }
            } else "?"
            "$direct ; sorties : $dev"
        }.getOrElse { "erreur $it" }
    }

    /** Ouvre le décodeur AC-4 de l'appareil ; null s'il refuse. */
    fun openAc4(log: (String) -> Unit): Ac4Decoder? {
        val name = ac4 ?: return null
        return runCatching { Device(name, AC4, log) as Ac4Decoder }
            .onFailure { log("  ouverture du décodeur $name refusée : $it") }.getOrNull()
    }

    private class Device(name: String, mime: String, private val log: (String) -> Unit) : Ac4Decoder {
        private val codec: MediaCodec = MediaCodec.createByCodecName(name)
        private val info = MediaCodec.BufferInfo()
        private var rate = 48000; private var ch = 2; private var enc = AudioFormat.ENCODING_PCM_16BIT

        init {
            try {
                val f = MediaFormat.createAudioFormat(mime, 48000, 2)
                f.setInteger(MediaFormat.KEY_MAX_INPUT_SIZE, 65536)
                codec.configure(f, null, null, 0)
                codec.start()
            } catch (e: Exception) { codec.release(); throw e }
        }

        override fun decode(buf: ByteArray, off: Int, len: Int, ptsUs: Long, pcm: (ShortArray, Int, Long) -> Unit) {
            var i = -1
            for (k in 0 until 50) {                                   // 500 ms au plus
                i = codec.dequeueInputBuffer(10_000)
                drain(pcm)
                if (i >= 0) break
            }
            if (i < 0) throw Ac4Exception("le décodeur n'accepte plus de données")
            val b = codec.getInputBuffer(i) ?: throw Ac4Exception("tampon d'entrée absent")
            b.clear()
            if (b.capacity() < len) { codec.queueInputBuffer(i, 0, 0, ptsUs, 0); return }
            b.put(buf, off, len)
            codec.queueInputBuffer(i, 0, len, ptsUs, 0)
            drain(pcm)
        }

        private fun drain(pcm: (ShortArray, Int, Long) -> Unit) {
            while (true) {
                val o = codec.dequeueOutputBuffer(info, 0)
                if (o == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                    val f = codec.outputFormat
                    rate = f.getInteger(MediaFormat.KEY_SAMPLE_RATE); ch = f.getInteger(MediaFormat.KEY_CHANNEL_COUNT)
                    enc = if (Build.VERSION.SDK_INT >= 24 && f.containsKey(MediaFormat.KEY_PCM_ENCODING))
                        f.getInteger(MediaFormat.KEY_PCM_ENCODING) else AudioFormat.ENCODING_PCM_16BIT
                    log("  décodeur : $rate Hz, $ch voies, format PCM $enc")
                    continue
                }
                if (o < 0) { if (o == MediaCodec.INFO_TRY_AGAIN_LATER) return else continue }
                var s = ShortArray(0)
                val at = info.presentationTimeUs
                try {
                    val b = codec.getOutputBuffer(o)
                    if (b != null && info.size > 0) {
                        if (rate != 48000) throw Ac4Exception("$rate Hz non pris en charge")
                        b.position(info.offset); b.limit(info.offset + info.size)
                        b.order(java.nio.ByteOrder.nativeOrder())
                        s = when (enc) {
                            AudioFormat.ENCODING_PCM_16BIT -> { val x = b.asShortBuffer(); ShortArray(x.remaining()).also { x.get(it) } }
                            AudioFormat.ENCODING_PCM_FLOAT -> { val x = b.asFloatBuffer()
                                ShortArray(x.remaining()) { (x.get() * 32767f).coerceIn(-32768f, 32767f).toInt().toShort() } }
                            else -> throw Ac4Exception("format PCM $enc non pris en charge")
                        }
                    }
                } finally { codec.releaseOutputBuffer(o, false) }
                if (s.isNotEmpty()) pcm(s, ch, at)
            }
        }

        override fun close() { runCatching { codec.stop() }; codec.release() }
    }
}
