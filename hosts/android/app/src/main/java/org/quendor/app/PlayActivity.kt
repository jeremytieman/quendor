package org.quendor.app

import android.os.Bundle
import androidx.appcompat.app.AppCompatActivity
import org.quendor.app.databinding.ActivityPlayBinding

/** Layer-1 shell. The text screen replaces this body in the next layer. */
class PlayActivity : AppCompatActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val binding = ActivityPlayBinding.inflate(layoutInflater)
        setContentView(binding.root)
        val engine = QuendorEngine()
        try {
            engine.create()
            binding.story.text = getString(R.string.ready, QuendorEngine.nativeVersion())
        } catch (error: Throwable) {
            binding.story.text = getString(
                R.string.engine_failed,
                error.message ?: error.javaClass.simpleName,
            )
        } finally {
            engine.destroy()
        }
    }
}
