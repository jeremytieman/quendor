package org.quendor.app

import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioTrack
import android.media.MediaPlayer
import android.media.ToneGenerator
import android.media.AudioManager
import java.io.File

/**
 * Plays Blorb samples and music on two channels. AIFF is decoded by the core
 * into PCM. Ogg and MP3 go through MediaPlayer. A natural end calls [onFinished].
 */
class SoundPlayer(
    private val cacheDir: File,
    private val onFinished: (channel: Int) -> Unit,
) {
    private var sampleTrack: AudioTrack? = null
    private var musicPlayer: MediaPlayer? = null
    private var sampleRepeatsLeft = 0
    private var musicRepeatsLeft = 0
    private var sampleGeneration = 0
    private var musicGeneration = 0
    private var paused = false
    private var tones: ToneGenerator? = null
    private val lock = Any()

    fun play(
        number: Int,
        effect: Int,
        volume: Int,
        repeats: Int,
        channel: Int,
        format: Int,
        data: ByteArray?,
    ) {
        synchronized(lock) {
            playLocked(number, effect, volume, repeats, channel, format, data)
        }
    }

    fun pause() {
        synchronized(lock) {
            paused = true
            sampleTrack?.pause()
            musicPlayer?.pause()
        }
    }

    fun resume() {
        synchronized(lock) {
            if (!paused) {
                return
            }
            paused = false
            sampleTrack?.play()
            musicPlayer?.start()
        }
    }

    fun release() {
        synchronized(lock) {
            stopChannel(CHANNEL_SAMPLE, notify = false)
            stopChannel(CHANNEL_MUSIC, notify = false)
            tones?.release()
            tones = null
        }
    }

    private fun playLocked(
        number: Int,
        effect: Int,
        volume: Int,
        repeats: Int,
        channel: Int,
        format: Int,
        data: ByteArray?,
    ) {
        if (number == 1 || number == 2 || format == FORMAT_BLEEP) {
            bleep(number)
            return
        }
        if (effect == 3 || effect == 4 || (number == 0 && effect >= 3)) {
            if (number == 0) {
                stopChannel(CHANNEL_SAMPLE, notify = false)
                stopChannel(CHANNEL_MUSIC, notify = false)
            } else {
                stopChannel(channel, notify = false)
            }
            return
        }
        if (effect == 1 || data == null) {
            return
        }
        val gain = volumeGain(volume)
        val plays = if (repeats <= 0) 1 else repeats
        if (channel == CHANNEL_MUSIC || format == FORMAT_OGG || format == FORMAT_MP3) {
            startMusic(data, format, gain, plays)
        } else {
            startSample(data, gain, plays)
        }
    }

    private fun startSample(aiff: ByteArray, gain: Float, repeats: Int) {
        stopChannel(CHANNEL_SAMPLE, notify = false)
        val decoded = QuendorEngine.nativeDecodeAiff(aiff)
        if (decoded == null || decoded.size < 8) {
            onFinished(CHANNEL_SAMPLE)
            return
        }
        val rate = le32(decoded, 0)
        val channels = decoded[4].toInt() and 0xFF
        val pcm = decoded.copyOfRange(8, decoded.size)
        val channelMask = if (channels >= 2) AudioFormat.CHANNEL_OUT_STEREO else AudioFormat.CHANNEL_OUT_MONO
        val track = AudioTrack.Builder()
            .setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_GAME)
                    .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION)
                    .build(),
            )
            .setAudioFormat(
                AudioFormat.Builder()
                    .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                    .setSampleRate(if (rate > 0) rate else 22050)
                    .setChannelMask(channelMask)
                    .build(),
            )
            .setBufferSizeInBytes(pcm.size.coerceAtLeast(2048))
            .setTransferMode(AudioTrack.MODE_STATIC)
            .build()
        track.write(pcm, 0, pcm.size)
        track.setVolume(gain)
        sampleRepeatsLeft = if (repeats >= 255) Int.MAX_VALUE else repeats
        val gen = ++sampleGeneration
        track.setPlaybackPositionUpdateListener(object : AudioTrack.OnPlaybackPositionUpdateListener {
            override fun onMarkerReached(track: AudioTrack) {
                synchronized(lock) {
                    if (gen != sampleGeneration) {
                        return
                    }
                    sampleRepeatsLeft -= 1
                    if (sampleRepeatsLeft > 0) {
                        track.stop()
                        track.reloadStaticData()
                        // A pause can land while this marker is running. Leave
                        // the reloaded sample stopped until resume().
                        if (!paused) {
                            track.play()
                        }
                    } else {
                        stopChannel(CHANNEL_SAMPLE, notify = true)
                    }
                }
            }

            override fun onPeriodicNotification(track: AudioTrack) {}
        })
        val frames = pcm.size / (2 * channels.coerceAtLeast(1))
        if (frames > 0) {
            track.notificationMarkerPosition = frames
        }
        sampleTrack = track
        if (!paused) {
            track.play()
        }
    }

    private fun startMusic(data: ByteArray, format: Int, gain: Float, repeats: Int) {
        stopChannel(CHANNEL_MUSIC, notify = false)
        val suffix = if (format == FORMAT_MP3) ".mp3" else ".ogg"
        val file = File(cacheDir, "quendor-music$suffix")
        file.writeBytes(data)
        val player = MediaPlayer()
        player.setAudioAttributes(
            AudioAttributes.Builder()
                .setUsage(AudioAttributes.USAGE_GAME)
                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                .build(),
        )
        player.setDataSource(file.absolutePath)
        player.setVolume(gain, gain)
        player.isLooping = repeats >= 255
        musicRepeatsLeft = if (repeats >= 255) Int.MAX_VALUE else repeats
        val gen = ++musicGeneration
        player.setOnCompletionListener {
            synchronized(lock) {
                if (gen != musicGeneration) {
                    return@setOnCompletionListener
                }
                musicRepeatsLeft -= 1
                if (musicRepeatsLeft > 0 && !player.isLooping) {
                    player.seekTo(0)
                    if (!paused) {
                        player.start()
                    }
                } else if (!player.isLooping) {
                    stopChannel(CHANNEL_MUSIC, notify = true)
                }
            }
        }
        try {
            player.prepare()
            musicPlayer = player
            if (!paused) {
                player.start()
            }
        } catch (_: Exception) {
            player.release()
            musicPlayer = null
            onFinished(CHANNEL_MUSIC)
        }
    }

    private fun stopChannel(channel: Int, notify: Boolean) {
        if (channel == CHANNEL_MUSIC) {
            musicGeneration += 1
            musicPlayer?.setOnCompletionListener(null)
            musicPlayer?.release()
            musicPlayer = null
        } else {
            sampleGeneration += 1
            sampleTrack?.setPlaybackPositionUpdateListener(null)
            sampleTrack?.stop()
            sampleTrack?.release()
            sampleTrack = null
        }
        if (notify) {
            onFinished(channel)
        }
    }

    private fun bleep(number: Int) {
        val tone = if (number == 2) ToneGenerator.TONE_CDMA_LOW_L else ToneGenerator.TONE_PROP_BEEP
        try {
            val gen = tones ?: ToneGenerator(AudioManager.STREAM_MUSIC, 80).also { tones = it }
            gen.startTone(tone, 150)
        } catch (_: Exception) {
            tones?.release()
            tones = null
        }
    }

    private fun volumeGain(volume: Int): Float {
        if (volume >= 255 || volume >= 8) {
            return 1f
        }
        if (volume <= 1) {
            return 0.15f
        }
        return volume / 8f
    }

    private fun le32(bytes: ByteArray, at: Int): Int {
        return (bytes[at].toInt() and 0xFF) or
            ((bytes[at + 1].toInt() and 0xFF) shl 8) or
            ((bytes[at + 2].toInt() and 0xFF) shl 16) or
            ((bytes[at + 3].toInt() and 0xFF) shl 24)
    }

    companion object {
        const val CHANNEL_SAMPLE = 0
        const val CHANNEL_MUSIC = 1
        const val FORMAT_BLEEP = 0
        const val FORMAT_AIFF = 1
        const val FORMAT_OGG = 2
        const val FORMAT_MP3 = 3
    }
}
